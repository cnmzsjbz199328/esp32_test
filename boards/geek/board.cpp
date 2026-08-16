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

/* ⚠️ 这张表**曾经写死 320x240 / 偏移 0,0**，也就是程序一直往一个比可视区
 *    大得多的窗口里画，超出的部分被硬件裁掉。屏幕上照样填满、照样没有黑带 ——
 *    「满屏无黑带」因此从一开始就骗过了所有人，这是整条探针线的起点。
 *
 * ⚠️ **off_x / off_y 是 raw 轴上的偏移，与 BSP_LCD_OFFSET_X/Y 的名字交叉对应**：
 *    MADCTL 0x70 置了 MV（行列交换），所以
 *      off_x (raw-x, CASET) = BSP_LCD_OFFSET_Y = 40
 *      off_y (raw-y, RASET) = BSP_LCD_OFFSET_X = 53
 *    可视窗口实测 raw-x[40,279] y[53,187]，即 240x135，两批盲测一致。 */
static const lcd_geom_t LCD_GEOMS[] = {
    { "visible 240x135", BSP_LCD_MADCTL, 240, 135, BSP_LCD_OFFSET_Y, BSP_LCD_OFFSET_X, 0 },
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

/* 【套 C】判据分辨力标定。套 B 把 raw-y 高端逼进了 [187,196] 这 10 行，
 *   再往下细分之前**必须先知道观察者能稳定认出多细的一条线** ——
 *   v3 就是栽在这里：拿 1px 亮线当判据，而 1px 亮线在这块屏上有明显色晕，
 *   照片里白线看着就是橙白的，整批结论作废。
 *   **判据分辨力低于被测量时，测出的差异可能全部来自判据自己。**
 *
 * 四条细带全画在**可视区正中**（raw-y 100~152，远离任何边界），
 *   所以「没看见」只可能是分辨不出，**不可能**是边界问题 ——
 *   这一套把「屏幕显示得出来吗」和「人判读得出来吗」两件事彻底分开。
 *
 * ⚠️ 四条细带**一律用白色**，颜色通道在这一套里是**有意关掉的**：
 *   这里被测的量就是「多细还能认出」，若各级再换颜色，
 *   就把厚度与色彩可辨性混在了一起 —— 那正是 v3 栽掉的那个混淆。
 *   代价是本套没有颜色这条校验通道，靠盲重复 + 对照兜底。
 *
 * ⚠️ 本套结论只对**白底黑幕**成立。后续细分阶梯因此也必须用白色，
 *   换成别的颜色就得重新标定分辨力。 */
static const probe_coord_t PROBE_SET_RESOL[PROBE_N] = {
    { "R_1", 'y', 100, 100, 0xFFFF, "白", 0, "1 行白线可稳定识别" },
    { "R_2", 'y', 115, 116, 0xFFFF, "白", 0, "2 行白线可稳定识别" },
    { "R_4", 'y', 130, 133, 0xFFFF, "白", 0, "4 行白线可稳定识别" },
    { "R_8", 'y', 145, 152, 0xFFFF, "白", 0, "8 行白线可稳定识别" },
    { "POS+", 'x', 150, 159, 0xFFFF, "白", +1, "阳性对照：正中央 10 列宽带，必须看见" },
    { "NEG-", 'x', 310, 319, 0x07E0, "青", -1, "阴性对照：远在可视区外，必须看不见" },
};

/* 【套 D】raw-y 高端行级细分。前提是套 C 已证判据分辨力够：
 *   1/2/4/8 行白线全部两次一致「看见」，对照 4/4 过
 *   （日志 baseline/geek_resolution_probe.log）。没有套 C 这一步，
 *   本套的「没看见」分不开两种原因 —— 带子在可视区外（要的信息），
 *   还是带子在可视区内但太细没注意到（判据失误）。两者长得一模一样。
 *
 * ⚠️ **对照与被测量同规格**，这是本套相对 A/B 的关键改进。
 *   A/B 的对照是 10 行粗带、画在正中，跟被测量既不同厚度也不同位置 ——
 *   那种对照只能证「人醒着」，证不到「人在这个难度下判读得准」。
 *   本套阳性 = 1 行白线画在 y=180（已知可见区内、贴近边界），
 *   阴性 = 1 行白线画在 y=215（套 B 已证 [212,221] 整段不可见）。
 *   **对照必须和被测量在同一个难度上，否则它测的不是这次判读。**
 *
 * 配合已知的「187 可见（三批）、197 不可见（套 B）」，
 *   四级 190/192/194/196 一批即可把高端边界卡到 ±1 行。
 *
 * ⚠️ 与套 C 同理，本套颜色恒为白，**颜色通道有意关掉**——
 *   被测量是位置，颜色一变就把位置与色彩可辨性混在一起。
 *   颜色永久绑定那条规矩针对的是 A/B 这类彩色编码套。 */
static const probe_coord_t PROBE_SET_YFINE[PROBE_N] = {
    { "D_90", 'y', 190, 190, 0xFFFF, "白",  0, "raw-y 高端 >= 190" },
    { "D_92", 'y', 192, 192, 0xFFFF, "白",  0, "raw-y 高端 >= 192" },
    { "D_94", 'y', 194, 194, 0xFFFF, "白",  0, "raw-y 高端 >= 194" },
    { "D_96", 'y', 196, 196, 0xFFFF, "白",  0, "raw-y 高端 >= 196（已顶到套 B 的下一级）" },
    { "POS+", 'y', 180, 180, 0xFFFF, "白", +1, "阳性对照：1 行，已知可见区内且贴近边界，必须看见" },
    { "NEG-", 'y', 215, 215, 0xFFFF, "白", -1, "阴性对照：1 行，套 B 已证此处不可见，必须看不见" },
};

/* 【套 E】判决 BSP_LCD_OFFSET_X 到底是 52 还是 53。
 *
 * 把 A/B/D 三批摆到一起：raw-x ⊆ [40,279]（偏移 40 + 240 列），
 *   raw-y 低端 >= 52、高端 ∈ [187,189]。按偏移 52 + 135 行算，
 *   可视 raw-y 应是 [52,186]，而 187 三批都可见 —— 跨度至少 136 行，比规格多。
 *
 * 解释：bsp_pins.h 的 `BSP_LCD_OFFSET_X 52` 标的是「[REF] 示例 Xstart+52」，
 *   **只来自厂商示例，没有实测背书**。1.14" 135x240 的 ST7789 常见偏移对是
 *   **40 / 53**，不是 40 / 52。若真值是 53，可视 raw-y = [53,187] 正好 135 行，
 *   与屏规格严丝合缝，那个多出来的差一次性消失。
 *
 * ⚠️ 本套的价值在于这个解释**做了会错的预测**，不是事后圆场：
 *      y=52  —— 偏移 53 则**看不见**，偏移 52 则看得见
 *      y=188 —— 偏移 53 则**看不见**，偏移 52 则看得见
 *   这两行是判决点，任一不符则解释作废。y=53 / y=187 两行两种假设都预测可见，
 *   放进来是**正向验证**：若它们反而看不见，说明整个模型都不对，
 *   而不是在 52/53 之间二选一。
 *
 * 对照沿用套 D 的同规格做法（1 行、边界附近）。 */
static const probe_coord_t PROBE_SET_OFFSET[PROBE_N] = {
    { "E_52", 'y',  52,  52, 0xFFFF, "白",  0, "y=52 可见 => 低端起点是 52，**偏移 53 的解释作废**" },
    { "E_53", 'y',  53,  53, 0xFFFF, "白",  0, "y=53 可见（两种假设都预测可见，正向验证）" },
    { "E_87", 'y', 187, 187, 0xFFFF, "白",  0, "y=187 可见（两种假设都预测可见，正向验证）" },
    { "E_88", 'y', 188, 188, 0xFFFF, "白",  0, "y=188 可见 => 高端超过 187，**偏移 53 的解释作废**" },
    { "POS+", 'y', 180, 180, 0xFFFF, "白", +1, "阳性对照：1 行，已知可见区内且贴近边界，必须看见" },
    { "NEG-", 'y', 215, 215, 0xFFFF, "白", -1, "阴性对照：1 行，套 B 已证此处不可见，必须看不见" },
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
static const char*          s_set_miss = "";   /* 单条「一致=没看见」时的解读 */
static const char*          s_set_hit  = "";   /* 有条目「看见」时的收尾提示 */

/* 批量模式：12 个试次自动轮播，每个停 5 秒并在屏上画出编号；
 * 放完一次性收「看见的编号」。判读仍由固件做 ——
 * ⚠️ 若让人把编号在对话里对成 y/n 再喂回来，就等于在最后一步
 *    重新塞进一个**看不见的转录环节**，前面所有防错都被它一笔勾销。 */
static bool     s_batch = false;
static bool     s_batch_collect = false;
static uint32_t s_batch_due = 0;
static char     s_batch_buf[48];
static uint8_t  s_batch_len = 0;
static const uint32_t BATCH_DWELL_MS = 5000;
static int8_t s_probe_ans[PROBE_N][2];   /* -1 未答 / 0 没看见 / 1 看见 */
static int    s_probe_trial = -1;        /* -1 = 未在跑 */

bool geek_probe_running(void) { return s_probe_trial >= 0; }

/* 3x5 数字字模。本板没有字库，而批量模式必须把试次编号画在屏幕上 ——
 * 编号只是序号，**不泄露坐标**，盲测性质不受影响。 */
static const uint8_t DIGIT_3X5[10][5] = {
    {7,5,5,5,7}, {2,6,2,2,7}, {7,1,7,4,7}, {7,1,7,1,7}, {5,5,7,1,1},
    {7,4,7,1,7}, {7,4,7,5,7}, {7,1,1,1,1}, {7,5,7,5,7}, {7,5,7,1,7},
};

/* 编号画在可视区右上角 raw x[240,273] y[60,85]。
 * ⚠️ 选这个位置是为了**离被测带子尽量远**：细带子最细只有 1 行，
 *   旁边摆一块亮斑会影响察觉（眩光、明适应），那等于给判据引入新噪声。
 *   y 向带子占 raw-x[120,200]，x 向带子占 raw-y[80,160]，此处两者都不沾。 */
static void probe_draw_index(uint8_t n)
{
    const uint8_t scale = 5;
    const uint16_t x0 = 240, y0 = 60;
    char buf[4];
    snprintf(buf, sizeof(buf), "%u", (unsigned)n);

    for (uint8_t d = 0; buf[d]; d++) {
        const uint8_t* g = DIGIT_3X5[buf[d] - '0'];
        for (uint8_t row = 0; row < 5; row++) {
            for (uint8_t col = 0; col < 3; col++) {
                if (!(g[row] & (1 << (2 - col)))) continue;
                const uint16_t px = x0 + d * (3 * scale + 3) + col * scale;
                const uint16_t py = y0 + row * scale;
                lcd_window_raw(px, py, px + scale - 1, py + scale - 1);
                lcd_fill_raw(scale, scale, 0x39E7);   /* 暗灰：看得清，又不至于晃眼 */
            }
        }
    }
}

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

    if (s_batch) probe_draw_index((uint8_t)(t + 1));

    /* ⚠️ 这里**故意不打印坐标和颜色**。打了，观察者就知道该期待什么。 */
    if (s_batch) {
        Serial.printf("[probe] 试次 %u/%u 已上屏\n",
                      (unsigned)(t + 1), (unsigned)PROBE_TRIALS);
    } else {
        Serial.printf("[probe] 试次 %u/%u —— 看见带子了吗？"
                      "看见发 y，没看见发 n；看见的话请连着说出颜色\n",
                      (unsigned)(t + 1), (unsigned)PROBE_TRIALS);
    }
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
            Serial.printf("[probe] %s(%s) raw-%c[%u,%u] 一致=没看见 => %s\n",
                          c.id, c.color_name, c.axis, c.a0, c.a1, s_set_miss);
        }
    }

    if (n_conflict) {
        Serial.printf("[probe] 结论：%s 套有 %u 个坐标自相矛盾，**本批不产出任何结论**\n",
                      s_set_name, n_conflict);
    } else if (n_crossed) {
        Serial.printf("[probe] 结论：%s 套有 %u 个坐标一致「看见」，%s\n",
                      s_set_name, n_crossed, s_set_hit);
    } else {
        Serial.printf("[probe] 结论：%s\n", s_set_ok);
    }
    Serial.println("[probe] ⚠️ 任何一种结论都**先不写进 bsp_pins.h** —— "
                   "边界值要两批独立数据一致才算数。");
}

static void probe_start(const probe_coord_t* set, const char* name,
                        const char* ok_line, const char* miss_line, const char* hit_line)
{
    s_set = set;
    s_set_name = name;
    s_set_ok = ok_line;
    s_set_miss = miss_line;
    s_set_hit = hit_line;
    /* 每批换一套试次顺序。开机后第一批用 #1 而不是 #0 —— #0 是 2026-08-07
     * 首批四边探针用过的那套，复现批必须避开它。 */
    s_order = (uint8_t)((s_order + 1) % PROBE_ORDER_SETS);
    for (uint8_t i = 0; i < PROBE_N; i++) { s_probe_ans[i][0] = -1; s_probe_ans[i][1] = -1; }
    s_probe_trial = 0;
    s_batch_collect = false;
    s_batch_len = 0;
    Serial.printf("[probe] %s 套开始：共 %u 个试次，顺序 #%u，每次屏幕上只有一条带子。\n",
                  name, (unsigned)PROBE_TRIALS, (unsigned)s_order);
    if (s_batch) {
        Serial.printf("[probe] 批量模式：每个试次停 %u 秒，编号画在屏幕右上角。\n",
                      (unsigned)(BATCH_DWELL_MS / 1000));
        Serial.println("[probe] 你只要记下**看见带子的那几个编号**，放完一次性发回来"
                       "（如 \"3 7 11\"，一个都没看见发 \"0\"）。");
        Serial.println("[probe] ⚠️ 漏看或拿不准的编号**不要猜** —— 发 x 中止重跑，"
                       "猜出来的答案在日志里和真答案长得一模一样。");
        s_batch_due = millis() + BATCH_DWELL_MS;
    } else {
        Serial.println("[probe] 规则：y=看见 / n=没看见 / x=中止。"
                       "坐标不告诉你，答完全部才判读 —— 这是有意的。");
    }
    probe_show(0);
}

void geek_lcd_edge_probe_start(void)
{
    probe_start(PROBE_SET_EDGE, "四边(A)",
                "四条边一致=没看见且对照通过 => 可视 raw = x[40,279] y[52,186] = 240x135",
                "该侧边界未越过此带，与推定一致",
                "按上面各行取**最高的那一条**作为已越过的下界");
}

void geek_lcd_yladder_start(void)
{
    probe_start(PROBE_SET_YLADDER, "y阶梯(B)",
                "四级一致=没看见 => raw-y 高端边界 < 187，"
                "**与套 A 的 Y_HI 直接冲突**，两批都不采信，回去查判据",
                "该侧边界未越过此带，与推定一致",
                "按上面各行取**最高的那一条**作为已越过的下界");
}

void geek_lcd_offset_start(void)
{
    probe_start(PROBE_SET_OFFSET, "偏移判决(E)",
                "四行全不可见 => 连 y=53/187 这两行正向验证都没过，"
                "**整个几何模型不对**，不是 52/53 二选一的问题",
                "此行不在可视区内",
                "看上面：**52 与 188 都没看见、53 与 187 都看见** 才支持偏移=53（可视 [53,187]=135 行）；"
                "只要 52 或 188 有一个看见，偏移=53 的解释即作废");
}

void geek_lcd_yfine_start(void)
{
    probe_start(PROBE_SET_YFINE, "y细分(D)",
                "四级一致=没看见 => raw-y 高端边界落在 [187,189]",
                "边界未到此行",
                "**取最高的那一条**为高端下界；它与相邻的「没看见」那级之间即为边界所在");
}

void geek_lcd_resolution_start(void)
{
    probe_start(PROBE_SET_RESOL, "分辨力(C)",
                "连 8 行白线都认不出 => **判据分辨力不足以支撑任何行级细分**，"
                "raw-y 高端只能停在 [187,196] 这个区间，先改观察条件（光线/角度/放大）",
                "该宽度**认不出**",
                "**取其中最细的那一条**作为可声称的最细粒度；比它更细的差异都可能来自判据自己");
}

/* 把「看见的编号」这一行落成 12 个试次的 y/n。
 * ⚠️ 未被报到的编号一律记「没看见」—— 漏看和真的没看见在这里**不可区分**。
 *    兜底的是对照：两个阳性对照试次只要漏掉一个，整批就会被判作废。
 *    所以提示里必须写清「漏看别猜，中止重跑」。 */
static void probe_apply_batch(const char* line)
{
    bool seen[PROBE_TRIALS] = { false };
    unsigned n = 0;
    bool have_digit = false;

    for (const char* p = line; ; p++) {
        if (*p >= '0' && *p <= '9') {
            n = n * 10 + (unsigned)(*p - '0');
            have_digit = true;
            continue;
        }
        if (have_digit) {
            if (n >= 1 && n <= PROBE_TRIALS) {
                seen[n - 1] = true;
            } else if (n != 0) {
                Serial.printf("[probe] ⚠️ 编号 %u 超出 1..%u，已忽略 —— 请核对后重发\n",
                              n, (unsigned)PROBE_TRIALS);
            }
            n = 0;
            have_digit = false;
        }
        if (!*p) break;
    }

    /* 把解析结果原样回显：转录错了要在判读**之前**看得见，
     * 判读之后再发现，人已经倾向于接受那个结论了。 */
    Serial.print("[probe] 收到「看见」的编号：");
    bool any = false;
    for (uint8_t i = 0; i < PROBE_TRIALS; i++) {
        if (seen[i]) { Serial.printf(" %u", (unsigned)(i + 1)); any = true; }
    }
    Serial.println(any ? "" : " (无)");

    for (uint8_t t = 0; t < PROBE_TRIALS; t++) {
        const uint8_t ci = PROBE_ORDER[t];
        s_probe_ans[ci][s_probe_ans[ci][0] < 0 ? 0 : 1] = seen[t] ? 1 : 0;
    }
    s_probe_trial = -1;
    s_batch_collect = false;
    probe_summary();
}

/* 批量模式的轮播。挂在 geek_probe_poll() 里，每轮 loop() 调一次。 */
static void probe_batch_tick(void)
{
    if (!s_batch || s_batch_collect || s_probe_trial < 0) return;
    if ((int32_t)(millis() - s_batch_due) < 0) return;

    s_probe_trial++;
    if (s_probe_trial >= PROBE_TRIALS) {
        s_batch_collect = true;
        s_batch_len = 0;
        lcd_window_raw(0, 0, 319, 239);
        lcd_fill_raw(320, 240, 0x0000);
        Serial.printf("[probe] %u 个试次放完。**把看见带子的编号发回来**"
                      "（如 \"3 7 11\"；一个都没看见发 \"0\"），回车结束。\n",
                      (unsigned)PROBE_TRIALS);
    } else {
        probe_show((uint8_t)s_probe_trial);
        s_batch_due = millis() + BATCH_DWELL_MS;
    }
}

/* 返回 true 表示这个字符被探针吃掉了 */
bool geek_probe_key(int ch)
{
    if (s_probe_trial < 0) return false;

    if (s_batch_collect) {
        if (ch == 'x' || ch == 'X') {
            s_probe_trial = -1;
            s_batch_collect = false;
            Serial.println("[probe] 已中止，本批不判读。");
        } else if (ch == '\r' || ch == '\n') {
            s_batch_buf[s_batch_len] = '\0';
            probe_apply_batch(s_batch_buf);
        } else if (s_batch_len + 1 < sizeof(s_batch_buf)) {
            s_batch_buf[s_batch_len++] = (char)ch;
        }
        return true;
    }

    if (s_batch) {
        /* 轮播中只认中止；此时任何 y/n 都是没意义的 —— 编号最后一起收。 */
        if (ch == 'x' || ch == 'X') {
            s_probe_trial = -1;
            Serial.println("[probe] 已中止，本批不判读。");
        }
        return true;
    }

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
    probe_batch_tick();

    while (Serial.available()) {
        const int ch = Serial.read();
        if (geek_probe_key(ch)) continue;

        /* 大写 = 批量模式（轮播 + 一次性收编号），小写 = 逐次问答。
         * 同一个字母管同一套探针，**大小写只改交互方式、不改被测的东西**——
         * 换成两套字母，迟早会出现「B 套用 j 跑」这种要记的对应关系。 */
        const bool batch = (ch >= 'A' && ch <= 'Z');
        const int  key   = batch ? (ch - 'A' + 'a') : ch;
        s_batch = batch;

        if (key == 'p') geek_lcd_edge_probe_start();
        else if (key == 'l') geek_lcd_yladder_start();
        else if (key == 'r') geek_lcd_resolution_start();
        else if (key == 'f') geek_lcd_yfine_start();
        else if (key == 'o') geek_lcd_offset_start();
        else if (key == '?') {
            Serial.println("[probe] p = 四边(A)  l = y高端阶梯(B)  r = 分辨力标定(C)");
            Serial.println("[probe] f = y行级细分(D)  o = 偏移 52/53 判决(E)");
            Serial.println("[probe] **小写** = 逐次问答，每次答 y/n");
            Serial.println("[probe] **大写** = 批量轮播，每个试次停 5 秒并在屏上画编号，"
                           "放完一次性发「看见的编号」（如 \"3 7 11\"）");
            Serial.println("[probe] 两种模式的试次、对照、盲重复完全相同，"
                           "只是应答方式不同；x 随时中止");
            Serial.println("[probe] ⚠️ D 依赖 C 的结论；C 没跑过就跑 D，"
                           "「没看见」分不开「在区外」和「太细没注意到」");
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

/* ── 极简 5x7 点阵字库：v0.7.0 新增，仅用于 Settings/About 菜单文字 ──────
 *
 * 这块板此前完全没有字库 —— bsp_ui_printf() 只写 Serial，屏幕从没显示过
 * 文字，只有校准图案和探针带子（纯色块，靠人眼判「有/没有」）。v0.7.0 加
 * Settings 菜单后用户反馈屏幕空白，需要真正的屏上文字。
 *
 * ⚠️ 只覆盖大写字母 + 数字 + 菜单文字实际用到的符号，未覆盖小写（渲染前
 *    统一转大写）。这是手写的点阵表，不是移植自哪个库 —— 目的是把风险
 *    可控在这一层：**不改动**上面 lcd_pixel/lcd_window_native 等任何一行，
 *    也不碰 lcd_init()/几何表，与 A-E 五套探针定死的成果完全不相交。
 *
 * 编码：每字符 7 字节 = 7 行，每字节低 5 位 = 5 列（bit4=最左列）。 */
struct glyph5x7_t { char ch; uint8_t rows[7]; };

static const glyph5x7_t FONT5X7[] = {
    { ' ', {0x00,0x00,0x00,0x00,0x00,0x00,0x00} },
    { '0', {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E} },
    { '1', {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E} },
    { '2', {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F} },
    { '3', {0x0E,0x11,0x01,0x06,0x01,0x11,0x0E} },
    { '4', {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02} },
    { '5', {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E} },
    { '6', {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E} },
    { '7', {0x1F,0x01,0x02,0x04,0x08,0x08,0x08} },
    { '8', {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E} },
    { '9', {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C} },
    { 'A', {0x04,0x0A,0x11,0x11,0x1F,0x11,0x11} },
    { 'B', {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E} },
    { 'C', {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E} },
    { 'D', {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E} },
    { 'E', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F} },
    { 'F', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10} },
    { 'G', {0x0E,0x11,0x10,0x17,0x11,0x11,0x0E} },
    { 'H', {0x11,0x11,0x11,0x1F,0x11,0x11,0x11} },
    { 'I', {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E} },
    { 'J', {0x01,0x01,0x01,0x01,0x01,0x11,0x0E} },
    { 'K', {0x11,0x12,0x14,0x18,0x14,0x12,0x11} },
    { 'L', {0x10,0x10,0x10,0x10,0x10,0x10,0x1F} },
    { 'M', {0x11,0x1B,0x15,0x11,0x11,0x11,0x11} },
    { 'N', {0x11,0x19,0x15,0x13,0x11,0x11,0x11} },
    { 'O', {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E} },
    { 'P', {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10} },
    { 'Q', {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D} },
    { 'R', {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11} },
    { 'S', {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E} },
    { 'T', {0x1F,0x04,0x04,0x04,0x04,0x04,0x04} },
    { 'U', {0x11,0x11,0x11,0x11,0x11,0x11,0x0E} },
    { 'V', {0x11,0x11,0x11,0x11,0x11,0x0A,0x04} },
    { 'W', {0x11,0x11,0x11,0x15,0x15,0x1B,0x11} },
    { 'X', {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11} },
    { 'Y', {0x11,0x11,0x0A,0x04,0x04,0x04,0x04} },
    { 'Z', {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F} },
    { '.', {0x00,0x00,0x00,0x00,0x00,0x00,0x04} },
    { ':', {0x00,0x04,0x00,0x00,0x04,0x00,0x00} },
    { '-', {0x00,0x00,0x00,0x1F,0x00,0x00,0x00} },
    { '/', {0x01,0x02,0x04,0x04,0x04,0x08,0x10} },
    { '!', {0x04,0x04,0x04,0x04,0x04,0x00,0x04} },
    { '(', {0x02,0x04,0x08,0x08,0x08,0x04,0x02} },
    { ')', {0x08,0x04,0x02,0x02,0x02,0x04,0x08} },
    { '&', {0x0C,0x12,0x14,0x08,0x15,0x12,0x0D} },
    { '+', {0x00,0x00,0x04,0x1F,0x04,0x00,0x00} },
    { '_', {0x00,0x00,0x00,0x00,0x00,0x00,0x1F} },
    { '>', {0x10,0x08,0x04,0x02,0x04,0x08,0x10} },
    { '<', {0x01,0x02,0x04,0x08,0x04,0x02,0x01} },
    { '=', {0x00,0x00,0x1F,0x00,0x1F,0x00,0x00} },
    { '*', {0x00,0x15,0x0A,0x1F,0x0A,0x15,0x00} },
    { '?', {0x0E,0x11,0x01,0x06,0x04,0x00,0x04} },
};
static const size_t FONT5X7_N = sizeof(FONT5X7) / sizeof(FONT5X7[0]);

static const uint8_t* glyph_rows(char c)
{
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    for (size_t i = 0; i < FONT5X7_N; i++) {
        if (FONT5X7[i].ch == c) return FONT5X7[i].rows;
    }
    return FONT5X7[0].rows;   /* 未收录的字符一律渲染成空格，不渲染垃圾像素 */
}

/* scale=1 时每字符占 6x8（含 1px 行列间距）。用 lcd_pixel 逐点画，
 * 因此自动继承 lcd_pixel() 里的 map 变换 —— 与校准图案走同一套坐标系统。 */
static void gfx_char(uint16_t x, uint16_t y, char c, uint16_t fg, uint16_t bg, uint8_t scale)
{
    const uint8_t* rows = glyph_rows(c);
    for (uint8_t ry = 0; ry < 7; ry++) {
        for (uint8_t rx = 0; rx < 5; rx++) {
            const bool on = (rows[ry] >> (4 - rx)) & 1;
            const uint16_t color = on ? fg : bg;
            for (uint8_t sy = 0; sy < scale; sy++) {
                for (uint8_t sx = 0; sx < scale; sx++) {
                    lcd_pixel((uint16_t)(x + rx * scale + sx), (uint16_t)(y + ry * scale + sy), color);
                }
            }
        }
    }
}

/* 一次画一整行文字，超出屏宽自动截断（不换行 —— 调用方自己控制行号）。
 * 小写字母统一转大写渲染，字库未覆盖小写。 */
void geek_gfx_text(uint16_t x, uint16_t y, const char* s, uint16_t fg, uint16_t bg, uint8_t scale)
{
    const uint16_t cell = (uint16_t)(6 * scale);
    const lcd_geom_t& g = lcd_geom();
    uint16_t cx = x;
    for (const char* p = s; *p; p++) {
        if (cx + cell > g.w) break;
        gfx_char(cx, y, *p, fg, bg, scale);
        cx = (uint16_t)(cx + cell);
    }
}

void geek_gfx_fill(uint16_t color)
{
    lcd_fill(color);
}

void geek_gfx_fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    lcd_rect(x, y, w, h, color);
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
