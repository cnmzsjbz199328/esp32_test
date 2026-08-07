#include <Arduino.h>
#include <SPI.h>
#include <stdarg.h>
#include "bsp.h"
#include "bsp_pins.h"

void geek_external_retest(void);

bool geek_probe_running(void);
void geek_probe_poll(void);

static const uint32_t LCD_SPI_HZ = 20000000;
static const uint8_t  BL_LEDC_CH = 0;

struct lcd_geom_t {
    const char* name;
    uint8_t madctl;
    uint16_t w;
    uint16_t h;
    uint16_t off_x;
    uint16_t off_y;
    uint8_t map;
};

static const lcd_geom_t LCD_GEOMS[] = {
    { "visible 320x240", BSP_LCD_MADCTL, 320, 240, 0, 0, 0 },
};

static int s_ui_line = 0;
static bool s_boot_down = false;
static uint8_t s_geom = 0;

static void lcd_cmd(uint8_t cmd)
{
    digitalWrite(BSP_PIN_LCD_CS, LOW);
    digitalWrite(BSP_PIN_LCD_DC, LOW);
    SPI.transfer(cmd);
    digitalWrite(BSP_PIN_LCD_CS, HIGH);
}

static void lcd_data(uint8_t data)
{
    digitalWrite(BSP_PIN_LCD_CS, LOW);
    digitalWrite(BSP_PIN_LCD_DC, HIGH);
    SPI.transfer(data);
    digitalWrite(BSP_PIN_LCD_CS, HIGH);
}

static void lcd_data16(uint16_t data)
{
    digitalWrite(BSP_PIN_LCD_CS, LOW);
    digitalWrite(BSP_PIN_LCD_DC, HIGH);
    SPI.transfer(data >> 8);
    SPI.transfer(data & 0xff);
    digitalWrite(BSP_PIN_LCD_CS, HIGH);
}

static const lcd_geom_t& lcd_geom(void)
{
    return LCD_GEOMS[s_geom];
}

static void lcd_window_raw(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    lcd_cmd(0x2A);
    lcd_data16(x0);
    lcd_data16(x1);
    lcd_cmd(0x2B);
    lcd_data16(y0);
    lcd_data16(y1);
    lcd_cmd(0x2C);
}

static void lcd_window_native(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    const lcd_geom_t& g = lcd_geom();
    lcd_window_raw(x0 + g.off_x, y0 + g.off_y, x1 + g.off_x, y1 + g.off_y);
}

static void lcd_fill_raw(uint16_t w, uint16_t h, uint16_t color)
{
    digitalWrite(BSP_PIN_LCD_CS, LOW);
    digitalWrite(BSP_PIN_LCD_DC, HIGH);
    for (uint32_t i = 0; i < (uint32_t)w * h; i++) {
        SPI.transfer(color >> 8);
        SPI.transfer(color & 0xff);
    }
    digitalWrite(BSP_PIN_LCD_CS, HIGH);
}

static void lcd_clear_gram(void)
{
    lcd_window_raw(0, 0, 319, 239);
    lcd_fill_raw(320, 240, 0x0000);
}

static void lcd_raw_gram_pattern(void)
{
    lcd_cmd(0x36);
    lcd_data(BSP_LCD_MADCTL);
    lcd_window_raw(0, 0, BSP_LCD_MEM_W - 1, BSP_LCD_MEM_H - 1);
    digitalWrite(BSP_PIN_LCD_CS, LOW);
    digitalWrite(BSP_PIN_LCD_DC, HIGH);
    for (uint16_t y = 0; y < BSP_LCD_MEM_H; y++) {
        for (uint16_t x = 0; x < BSP_LCD_MEM_W; x++) {
            uint16_t color;
            if (x < BSP_LCD_MEM_W / 2 && y < BSP_LCD_MEM_H / 2) {
                color = 0xF800;
            } else if (x >= BSP_LCD_MEM_W / 2 && y < BSP_LCD_MEM_H / 2) {
                color = 0x07E0;
            } else if (x < BSP_LCD_MEM_W / 2) {
                color = 0x001F;
            } else {
                color = 0xFFFF;
            }
            if ((x % 40) == 0 || (y % 40) == 0) color = 0xFFE0;
            SPI.transfer(color >> 8);
            SPI.transfer(color & 0xff);
        }
    }
    digitalWrite(BSP_PIN_LCD_CS, HIGH);
}

static void lcd_raw_swapped_pattern(void)
{
    lcd_cmd(0x36);
    lcd_data(BSP_LCD_MADCTL);
    lcd_window_raw(0, 0, BSP_LCD_MEM_H - 1, BSP_LCD_MEM_W - 1);
    digitalWrite(BSP_PIN_LCD_CS, LOW);
    digitalWrite(BSP_PIN_LCD_DC, HIGH);
    for (uint16_t y = 0; y < BSP_LCD_MEM_W; y++) {
        for (uint16_t x = 0; x < BSP_LCD_MEM_H; x++) {
            uint16_t color;
            if (x < BSP_LCD_MEM_H / 2 && y < BSP_LCD_MEM_W / 2) {
                color = 0xF800;
            } else if (x >= BSP_LCD_MEM_H / 2 && y < BSP_LCD_MEM_W / 2) {
                color = 0x07E0;
            } else if (x < BSP_LCD_MEM_H / 2) {
                color = 0x001F;
            } else {
                color = 0xFFFF;
            }
            if ((x % 40) == 0 || (y % 40) == 0) color = 0xFFE0;
            SPI.transfer(color >> 8);
            SPI.transfer(color & 0xff);
        }
    }
    digitalWrite(BSP_PIN_LCD_CS, HIGH);
}

static void lcd_fill(uint16_t color)
{
    const lcd_geom_t& g = lcd_geom();
    lcd_window_native(0, 0, g.w - 1, g.h - 1);
    lcd_fill_raw(g.w, g.h, color);
}

static void lcd_pixel_native(uint16_t x, uint16_t y, uint16_t color)
{
    lcd_window_native(x, y, x, y);
    digitalWrite(BSP_PIN_LCD_CS, LOW);
    digitalWrite(BSP_PIN_LCD_DC, HIGH);
    SPI.transfer(color >> 8);
    SPI.transfer(color & 0xff);
    digitalWrite(BSP_PIN_LCD_CS, HIGH);
}

/* ── 可视边界探针 v7：逐试次 + 盲重复 + 对照 ─────────────────
 *
 * v6 停在一个**直接冲突**上：同一坐标 raw-x[280,289]，v4 报「完全不可见」，
 * v6 报「蓝色可见」。两次相反的观察说明还有未受控的变量，此时继续拟合边界，
 * 只会把一个不可复现的观察固化成 BSP 常数。v7 不去调边界值，
 * **先把判据本身修到能自证可靠**，三处改动各针对一个已暴露的失效：
 *
 * ① 一次只画一条带子。v1–v6 都是一屏多条，观察者要在多条之间对色、
 *    要把「哪条贴边」翻译成方位。信息一多，答案就掺进了推理。
 *    现在每个试次屏幕上只有黑底 + 一条带，问题退化成一个二值判断。
 *
 * ② 颜色到坐标是**永久绑定**，跨版本不得重排。v4 让蓝代表 x[260,269]，
 *    v6 又让蓝代表 x[280,289] —— 同一编码换了含义，观察者凭上一轮印象
 *    对色就会答错，而这个错误从外部完全看不出来。下表的六种颜色从此锁死。
 *    颜色在这一版不再承担「区分哪条边」的功能（一次本来就只有一条），
 *    它承担的是**第二条独立的应答通道**：观察者报 y/n 的同时报颜色，
 *    颜色与本试次不符 => 这一答无效，与 y/n 对不对无关。
 *
 * ③ 每个坐标盲测两次，且混入一阳一阴两个对照。
 *    - 阳性对照（白，正中）必须看见，阴性对照（青，远在外面）必须看不见；
 *      任一对照答错 => **整批作废**，不是「大部分对就采信」。
 *      v3 的教训是判据分辨力可能低于被测量，对照就是量分辨力的尺子。
 *    - 试次顺序打散，同一坐标的两次不相邻（最小间隔 4 试次），
 *      且试次提示里**不打印坐标**，观察者无从预期答案、也无从凭记忆复述上一次。
 *      两次不一致就照实报「矛盾」，不取多数、不取平均。
 *
 * 前六版：v1 否掉「可视 320 宽」（唯一确凿结论）；v2 粗定横向 [40,279]；
 * v3 用 1px 线，结论被 v4 整批推翻作废；v4 定死 raw-x 右边界 279；
 * v5 四边同测但方位歧义；v6 颜色带身份，撞出上述冲突。 */

struct probe_coord_t {
    const char* id;
    char        axis;       /* 'x' / 'y' —— 带子横跨的是另一根轴 */
    uint16_t    a0, a1;
    uint16_t    color;
    const char* color_name;
    int8_t      expect;     /* +1 必须看见 / -1 必须看不见 / 0 待测 */
    const char* meaning;
};

/* ⚠️ **颜色列已锁死**。改颜色 = 让历史日志里的「我看见红色」变成另一件事。
 *    新增坐标请用新颜色，不要重排已有的。 */
#define PROBE_N 6   /* 每套探针固定 6 个坐标（4 待测 + 一阳一阴对照） */

/* 【套 A】四边探针。2026-08-07 首批实测：对照 4/4 过、颜色通道 4/4 相符，
 *   X_LO/X_HI/Y_LO 一致「没看见」，**Y_HI 一致「看见」**。
 *   —— v6 的「蓝色可见」不可复现，作废；而推定的 y[52,186] 被证伪。
 *   日志见 baseline/geek_edge_probe_v7.log。 */
static const probe_coord_t PROBE_SET_EDGE[PROBE_N] = {
    { "X_LO", 'x',  30,  39, 0xF800, "红",   0, "raw-x 低端边界 < 40（可视比 [40,..] 更宽）" },
    { "X_HI", 'x', 280, 289, 0x001F, "蓝",   0, "raw-x 高端边界 > 279 —— v4/v6 冲突就在这条" },
    { "Y_LO", 'y',  42,  51, 0xFFE0, "黄",   0, "raw-y 低端边界 < 52" },
    { "Y_HI", 'y', 187, 196, 0xF81F, "品红", 0, "raw-y 高端边界 > 186" },
    { "POS+", 'x', 150, 159, 0xFFFF, "白",  +1, "阳性对照：正中央，必须看见" },
    { "NEG-", 'x', 310, 319, 0x07E0, "青",  -1, "阴性对照：远在推定可视区外，必须看不见" },
};

/* 【套 B】raw-y 高端阶梯。套 A 逼出的算术矛盾：Y_LO 不可见 => 低端 >= 52，
 *   Y_HI 可见 => 高端 >= 187，可视区在 raw-y 方向**至少 145 行**，
 *   而这块屏的规格是 135 行 —— 145 > 135 物理上讲不通。
 *
 * ⚠️ 阶梯**故意取粗**（三级跨到 raw-y 顶端 239），不做细分。
 *   若最高一级（紫 [230,239]）也可见，则可视跨度 >= 188 行，
 *   「135 行落在 raw-y」这个模型整个就不成立 —— 那时该重想模型，
 *   而不是拿细分阶梯去给一个错模型拟合边界。**先定量级，再定值。**
 *
 * 品红仍是 [187,196]：它在这套里既是阶梯的最低一级，
 *   也是套 A 那条结论的**跨套复现锚点** —— 同一坐标、同一颜色、不同批次。 */
static const probe_coord_t PROBE_SET_YLADDER[PROBE_N] = {
    { "L_87", 'y', 187, 196, 0xF81F, "品红", 0, "raw-y 高端 >= 187（跨套复现套 A 的 Y_HI）" },
    { "L_97", 'y', 197, 206, 0xFD20, "橙",   0, "raw-y 高端 >= 197" },
    { "L_12", 'y', 212, 221, 0x8410, "灰",   0, "raw-y 高端 >= 212" },
    { "L_30", 'y', 230, 239, 0x780F, "紫",   0, "raw-y 高端 >= 230，已到 GRAM 顶（可视跨度 >= 188 行）" },
    { "POS+", 'x', 150, 159, 0xFFFF, "白",  +1, "阳性对照：正中央，必须看见" },
    { "NEG-", 'x', 310, 319, 0x07E0, "青",  -1, "阴性对照：远在推定可视区外，必须看不见" },
};

/* 每个坐标两次，同一坐标两次间隔 >= 4 个试次。
 *
 * ⚠️ **必须有多套顺序，且每跑一次换一套。**只有一套写死的顺序时，
 *   「独立复现」是假的：观察者不需要记住坐标，只要记住「第 2 次和第 6 次我答了 y」
 *   就能把上一批原样背出来，而背出来的一批**看起来与前一批完美一致**——
 *   这正是复现应该排除的东西，却被顺序固定给放了进来。
 *   （这与颜色编码跨版本漂移是同一类问题：判据自己携带了信息。）
 *
 * 用哪一套会打进日志，批次之间因此可比对、可追。 */
static const uint8_t PROBE_ORDERS[][12] = {
    { 0, 4, 2, 5, 1, 3, 2, 0, 5, 4, 3, 1 },
    { 3, 1, 5, 0, 4, 2, 1, 3, 0, 2, 5, 4 },
    { 5, 2, 0, 3, 4, 1, 0, 5, 3, 1, 2, 4 },
};
static const uint8_t PROBE_TRIALS = 12;
static const uint8_t PROBE_ORDER_SETS = sizeof(PROBE_ORDERS) / sizeof(PROBE_ORDERS[0]);

static uint8_t s_order = 0;                    /* 本批用的顺序号 */
#define PROBE_ORDER (PROBE_ORDERS[s_order])

static const probe_coord_t* s_set      = PROBE_SET_EDGE;
static const char*          s_set_name = "";
static const char*          s_set_ok   = "";   /* 四条全「没看见」时的结论句 */
static int8_t s_probe_ans[PROBE_N][2];   /* -1 未答 / 0 没看见 / 1 看见 */
static int    s_probe_trial = -1;        /* -1 = 未在跑 */

bool geek_probe_running(void) { return s_probe_trial >= 0; }

static void probe_show(uint8_t t)
{
    const probe_coord_t& c = s_set[PROBE_ORDER[t]];

    lcd_cmd(0x36);
    lcd_data(BSP_LCD_MADCTL);
    lcd_window_raw(0, 0, 319, 239);
    lcd_fill_raw(320, 240, 0x0000);

    if (c.axis == 'x') {
        lcd_window_raw(c.a0, 80, c.a1, 160);
        lcd_fill_raw((uint16_t)(c.a1 - c.a0 + 1), 81, c.color);
    } else {
        lcd_window_raw(120, c.a0, 200, c.a1);
        lcd_fill_raw(81, (uint16_t)(c.a1 - c.a0 + 1), c.color);
    }

    /* ⚠️ 这里**故意不打印坐标和颜色**。打了，观察者就知道该期待什么。 */
    Serial.printf("[probe] 试次 %u/%u —— 看见带子了吗？"
                  "看见发 y，没看见发 n；看见的话请连着说出颜色\n",
                  (unsigned)(t + 1), (unsigned)PROBE_TRIALS);
}

static void probe_summary(void)
{
    Serial.println("[probe] ── 判读 ──");

    bool control_bad = false;
    for (uint8_t i = 0; i < PROBE_N; i++) {
        const probe_coord_t& c = s_set[i];
        if (c.expect == 0) continue;
        const int8_t want = c.expect > 0 ? 1 : 0;
        if (s_probe_ans[i][0] != want || s_probe_ans[i][1] != want) {
            control_bad = true;
            Serial.printf("[probe] %s(%s) %s 对照答错：得到 %d/%d，应为 %d/%d\n",
                          c.id, c.color_name, c.meaning,
                          s_probe_ans[i][0], s_probe_ans[i][1], want, want);
        }
    }

    if (control_bad) {
        /* 对照错了就没有「其余部分还能用」这回事 —— 对照测的正是
         * 观察者+屏幕这套判据本身，判据不成立，它读出的一切都不成立。 */
        Serial.printf("[probe] ⚠️ **整批作废**：%s 套对照未通过，本批一个结论都不采信。\n",
                      s_set_name);
        Serial.println("[probe] 先查判据：屏幕是否被外壳遮住一圈？光线是否看不清暗色带？"
                       "y/n 是否发反了？排除后重跑 p。");
        return;
    }

    /* ⚠️ 这两个计数存在的唯一理由：最后那句总结**必须由本批数据推出来**，
     *    不能是一句无条件打印的话。v0.6.1 初版就是无条件打印
     *    「四条边全部一致=没看见 => 240x135」，而同一屏上方 Y_HI 明明报了「看见」——
     *    **一次判读里自己和自己打架**，且矛盾的那句更像结论、更容易被抄进文档。
     *    这与 BSP 里「同一事实两处会漂」是同一个毛病，只是漂在了一次输出内部。 */
    uint8_t n_conflict = 0, n_crossed = 0;

    for (uint8_t i = 0; i < PROBE_N; i++) {
        const probe_coord_t& c = s_set[i];
        if (c.expect != 0) continue;
        const int8_t a = s_probe_ans[i][0], b = s_probe_ans[i][1];
        if (a != b) {
            n_conflict++;
            Serial.printf("[probe] %s(%s) raw-%c[%u,%u] **矛盾**：两次盲测答 %d / %d"
                          " —— 不取多数，此边界维持未定\n",
                          c.id, c.color_name, c.axis, c.a0, c.a1, a, b);
        } else if (a) {
            n_crossed++;
            Serial.printf("[probe] %s(%s) raw-%c[%u,%u] 一致=看见 => %s\n",
                          c.id, c.color_name, c.axis, c.a0, c.a1, c.meaning);
        } else {
            Serial.printf("[probe] %s(%s) raw-%c[%u,%u] 一致=没看见"
                          " => 该侧边界未越过此带，与推定一致\n",
                          c.id, c.color_name, c.axis, c.a0, c.a1);
        }
    }

    if (n_conflict) {
        Serial.printf("[probe] 结论：%s 套有 %u 个坐标自相矛盾，**本批不产出任何边界值**\n",
                      s_set_name, n_conflict);
    } else if (n_crossed) {
        Serial.printf("[probe] 结论：%s 套有 %u 个坐标一致「看见」，"
                      "按上面各行取**最高的那一条**作为已越过的下界\n",
                      s_set_name, n_crossed);
    } else {
        Serial.printf("[probe] 结论：%s\n", s_set_ok);
    }
    Serial.println("[probe] ⚠️ 任何一种结论都**先不写进 bsp_pins.h** —— "
                   "边界值要两批独立数据一致才算数。");
}

static void probe_start(const probe_coord_t* set, const char* name, const char* ok_line)
{
    s_set = set;
    s_set_name = name;
    s_set_ok = ok_line;
    /* 每批换一套试次顺序。开机后第一批用 #1 而不是 #0 —— #0 是 2026-08-07
     * 首批四边探针用过的那套，复现批必须避开它。 */
    s_order = (uint8_t)((s_order + 1) % PROBE_ORDER_SETS);
    for (uint8_t i = 0; i < PROBE_N; i++) { s_probe_ans[i][0] = -1; s_probe_ans[i][1] = -1; }
    s_probe_trial = 0;
    Serial.printf("[probe] %s 套开始：共 %u 个试次，顺序 #%u，每次屏幕上只有一条带子。\n",
                  name, (unsigned)PROBE_TRIALS, (unsigned)s_order);
    Serial.println("[probe] 规则：y=看见 / n=没看见 / x=中止。"
                   "坐标不告诉你，答完全部才判读 —— 这是有意的。");
    probe_show(0);
}

void geek_lcd_edge_probe_start(void)
{
    probe_start(PROBE_SET_EDGE, "四边(A)",
                "四条边一致=没看见且对照通过 => 可视 raw = x[40,279] y[52,186] = 240x135");
}

void geek_lcd_yladder_start(void)
{
    probe_start(PROBE_SET_YLADDER, "y阶梯(B)",
                "四级一致=没看见 => raw-y 高端边界 < 187，"
                "**与套 A 的 Y_HI 直接冲突**，两批都不采信，回去查判据");
}

/* 返回 true 表示这个字符被探针吃掉了 */
bool geek_probe_key(int ch)
{
    if (s_probe_trial < 0) return false;

    int8_t v;
    if (ch == 'y' || ch == 'Y') v = 1;
    else if (ch == 'n' || ch == 'N') v = 0;
    else if (ch == 'x' || ch == 'X') {
        s_probe_trial = -1;
        Serial.println("[probe] 已中止，本批不判读。");
        return true;
    } else if (ch == '\r' || ch == '\n' || ch == ' ') {
        return true;
    } else {
        Serial.println("[probe] 只收 y / n / x");
        return true;
    }

    const uint8_t ci = PROBE_ORDER[s_probe_trial];
    s_probe_ans[ci][s_probe_ans[ci][0] < 0 ? 0 : 1] = v;
    s_probe_trial++;

    if (s_probe_trial >= PROBE_TRIALS) {
        s_probe_trial = -1;
        probe_summary();
    } else {
        probe_show((uint8_t)s_probe_trial);
    }
    return true;
}

/* 非阻塞收键。挂在 bsp_button_monitor() 里 —— 那是 loop() 每轮都会调到的
 * 板级函数中唯一与「人机输入」同类的一个，与 1.54 板判读台的安排一致。 */
void geek_probe_poll(void)
{
    while (Serial.available()) {
        const int ch = Serial.read();
        if (geek_probe_key(ch)) continue;
        if (ch == 'p' || ch == 'P') geek_lcd_edge_probe_start();
        else if (ch == 'l' || ch == 'L') geek_lcd_yladder_start();
        else if (ch == '?') {
            Serial.println("[probe] p = 四边探针(套 A)  l = raw-y 高端阶梯(套 B)");
            Serial.println("[probe] 两套都是 12 试次，y=看见 / n=没看见 / x=中止");
        }
    }
}

static void lcd_pixel(uint16_t x, uint16_t y, uint16_t color)
{
    const lcd_geom_t& g = lcd_geom();
    if (x >= g.w || y >= g.h) return;

    uint16_t nx = x;
    uint16_t ny = y;
    switch (g.map) {
        case 1:
            nx = y;
            ny = 239 - x;
            break;
        case 2:
            nx = 134 - y;
            ny = x;
            break;
        default:
            break;
    }
    lcd_pixel_native(nx, ny, color);
}

static void lcd_hline(uint16_t x, uint16_t y, uint16_t w, uint16_t color)
{
    for (uint16_t i = 0; i < w; i++) {
        lcd_pixel(x + i, y, color);
    }
}

static void lcd_vline(uint16_t x, uint16_t y, uint16_t h, uint16_t color)
{
    for (uint16_t i = 0; i < h; i++) {
        lcd_pixel(x, y + i, color);
    }
}

static void lcd_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    for (uint16_t yy = 0; yy < h; yy++) {
        lcd_hline(x, y + yy, w, color);
    }
}

static void lcd_init(void)
{
    pinMode(BSP_PIN_LCD_CS, OUTPUT);
    pinMode(BSP_PIN_LCD_DC, OUTPUT);
    pinMode(BSP_PIN_LCD_RST, OUTPUT);
    digitalWrite(BSP_PIN_LCD_CS, HIGH);
    digitalWrite(BSP_PIN_LCD_RST, LOW);
    delay(20);
    digitalWrite(BSP_PIN_LCD_RST, HIGH);
    delay(20);

    SPI.begin(BSP_PIN_LCD_SCLK, BSP_PIN_LCD_MISO, BSP_PIN_LCD_MOSI, BSP_PIN_LCD_CS);
    SPI.beginTransaction(SPISettings(LCD_SPI_HZ, MSBFIRST, SPI_MODE0));

    lcd_cmd(0x36); lcd_data(lcd_geom().madctl);
    lcd_cmd(0x3A); lcd_data(0x05);
    lcd_cmd(0xB2); lcd_data(0x0C); lcd_data(0x0C); lcd_data(0x00); lcd_data(0x33); lcd_data(0x33);
    lcd_cmd(0xB7); lcd_data(0x35);
    lcd_cmd(0xBB); lcd_data(0x19);
    lcd_cmd(0xC0); lcd_data(0x2C);
    lcd_cmd(0xC2); lcd_data(0x01);
    lcd_cmd(0xC3); lcd_data(0x12);
    lcd_cmd(0xC4); lcd_data(0x20);
    lcd_cmd(0xC6); lcd_data(0x0F);
    lcd_cmd(0xD0); lcd_data(0xA4); lcd_data(0xA1);
    lcd_cmd(0xE0);
    const uint8_t pvgam[] = {0xD0,0x04,0x0D,0x11,0x13,0x2B,0x3F,0x54,0x4C,0x18,0x0D,0x0B,0x1F,0x23};
    for (uint8_t v : pvgam) lcd_data(v);
    lcd_cmd(0xE1);
    const uint8_t nvgam[] = {0xD0,0x04,0x0C,0x11,0x13,0x2C,0x3F,0x44,0x51,0x2F,0x1F,0x1F,0x20,0x23};
    for (uint8_t v : nvgam) lcd_data(v);
    if (BSP_LCD_INVERT) lcd_cmd(0x21);
    lcd_cmd(0x11);
    delay(120);
    lcd_cmd(0x29);
}

void bsp_board_init(void)
{
    ledcSetup(BL_LEDC_CH, 5000, 8);
    ledcAttachPin(BSP_PIN_LCD_BL, BL_LEDC_CH);
    ledcWrite(BL_LEDC_CH, 140);

    pinMode(BSP_PIN_BTN_BOOT, INPUT_PULLUP);
}

void bsp_power_off(void) {}
bool bsp_button_pressed(bsp_btn_t b)
{
    return b == BSP_BTN_BOOT && digitalRead(BSP_PIN_BTN_BOOT) == LOW;
}

const char* bsp_button_name(bsp_btn_t b)
{
    return b == BSP_BTN_BOOT ? "BOOT" : NULL;
}

void bsp_ui_init(void)
{
    lcd_init();
    lcd_clear_gram();
    lcd_fill(0x0000);
}

void bsp_ui_clear(void)
{
    s_ui_line = 0;
    lcd_clear_gram();
    lcd_fill(0x0000);
    Serial.println("[ui] clear");
}

void bsp_ui_printf(const char* fmt, ...)
{
    char buf[160];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    Serial.print(buf);
    s_ui_line++;
}

void bsp_ui_status(int line, const char* fmt, ...) {}
void bsp_ui_bar(int slot, uint16_t value, uint16_t max) {}
void bsp_ui_flush(void) {}
uint16_t bsp_ui_cols(void) { return 40; }
uint16_t bsp_ui_rows(void) { return 30; }

void bsp_display_calibration_pattern(void)
{
    lcd_cmd(0x36);
    lcd_data(lcd_geom().madctl);
    Serial.printf("[lcd] geom %u %s\n", s_geom, lcd_geom().name);

    static const uint16_t c[] = { 0xF800, 0x07E0, 0x001F, 0xFFE0 };
    const lcd_geom_t& g = lcd_geom();
    lcd_clear_gram();
    lcd_fill(0x0000);
    for (int i = 0; i < 4; i++) {
        lcd_hline(8, i, g.w - 16, c[i]);
        lcd_hline(8, g.h - 1 - i, g.w - 16, c[i]);
        lcd_vline(i, 8, g.h - 16, c[i]);
        lcd_vline(g.w - 1 - i, 8, g.h - 16, c[i]);
    }
    lcd_rect(8, 8, 14, 14, 0xF800);
    lcd_rect(g.w - 22, 8, 14, 14, 0x07E0);
    lcd_rect(8, g.h - 22, 14, 14, 0x001F);
    lcd_rect(g.w - 22, g.h - 22, 14, 14, 0xFFFF);
    lcd_hline(0, g.h / 2, g.w, 0xFFFF);
    lcd_vline(g.w / 2, 0, g.h, 0xFFFF);
}

bool bsp_audio_ready(void) { return false; }
void bsp_audio_beep_startup(void) {}
void bsp_audio_tone(uint32_t freq, uint32_t ms) {}
void bsp_led_selftest_sweep(void) {}
void bsp_led_rainbow_step(void) {}
void bsp_led_clear(void) {}
void bsp_button_monitor(void)
{
    /* 判读台的收键放在 20ms 节流**之前**：节流对串口没有意义，
     * 放在之后只会让每个 y/n 平白多等一轮。 */
    geek_probe_poll();

    static uint32_t last = 0;
    if (millis() - last < 20) return;
    last = millis();

    const bool now = bsp_button_pressed(BSP_BTN_BOOT);
    if (now == s_boot_down) return;
    s_boot_down = now;
    Serial.printf("[btn] BOOT %s\n", now ? "DOWN" : "UP");
    if (now) {
        /* ⚠️ 探针在跑时**不重画标定图** —— 重画会把当前试次的带子抹掉，
         * 而观察者不会知道自己看的已经是另一张图，照样会给出一个答案。
         * 误触 BOOT 是很容易发生的，这里必须挡住。 */
        if (geek_probe_running()) {
            Serial.println("[btn] 探针进行中，忽略 BOOT 重画（发 x 可中止探针）");
            return;
        }
        bsp_display_calibration_pattern();
        geek_external_retest();
    }
}
void bsp_mic_meter(void) {}
uint32_t bsp_battery_mv(void) { return 0; }
int bsp_battery_level(void) { return 0; }
bool bsp_charge_raw(void) { return false; }

const char* bsp_version_string(void)
{
    return BSP_VERSION_STRING;
}
