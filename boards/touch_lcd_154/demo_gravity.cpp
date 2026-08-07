#include "bsp.h"
#include "bsp_pins.h"
#include "display.h"
#include "touch.h"
#include "imu.h"

/* ── 重力小球：触摸与姿态的联合判读 ─────────────────────────
 *
 * 手指点屏幕生成小球，倾斜板子小球朝低处滚。
 *
 * **这不是自检项，是一个判读工具**，跟 bsp_touch_monitor() 的笔迹、
 * bsp_mic_meter() 的电平条同类：机器判不了的事情，交给眼睛。
 * 它不进 bsp_selftest_board_specific()，也不产生 PASS/WARN/FAIL，
 * 因此**不影响 baseline 日志**（回归跑的是自检，demo 默认不启动）。
 *
 * ── 它证的是什么 ──────────────────────────────────────────
 *
 * v0.14.0 的四角按压验了触摸坐标映射，v0.15.0 的静止模长验了加速度链路，
 * 但**两条线都没验过 IMU 三轴与屏幕坐标的方向对应** —— 而这正是本 demo 的判据：
 *
 *   小球往哪边滚 = 固件认为的「低处」在哪边。
 *   板子往哪边倾 = 物理上的「低处」在哪边。
 *   两者一致，说明下面这四个常量对了；不一致，说明它们错了。
 *
 * ⚠️ **这一条以前没有任何判据。** 静止模长是**方向无关**的标量：
 * 三轴接反、某轴符号反、x 与 y 对调，模长照样是 1000mg，自检照样 PASS。
 * v0.15.0 那句「不可能蒙对」说的是「链路通不通」，不是「方向对不对」——
 * 方向那一维，1g 判据一点都测不到。
 *
 * ── 它证不到什么（重要，别拿它当万能判据）────────────────
 *
 * ⚠️ **小球滚错方向时，这个 demo 分不出是 IMU 轴错了还是触摸坐标错了。**
 * 它把两条链路串在了一起，任何一头反了都表现为「滚的方向不对」。
 * 之所以还能用，是因为**触摸那一头已经被 v0.14.0 的四角按压单独钉死了**
 * （左上 (8,30) / 右上 (238,47) / 右下 (239,236)，无交换无镜像无偏移）。
 * 有那次结果垫底，这里的异常才能归到 IMU 一侧。
 *
 * **顺序不能反**：先有单独验过的触摸，才轮得到这个联测。
 * 拿一个双未知的联测去同时定两个未知数，是解不出来的 —— 这跟
 * TP_INT 必须带对照组、Mic 的 peak 非 0 证不到 DIN 是同一类错误。
 *
 * 另外它也证不到量程标度：小球滚快滚慢取决于下面 GRAVITY_PX_S2 这个
 * 手调的观感常量，**不是**物理量。别从「滚得挺自然」推出「4096 LSB/g 对」，
 * 那个数的依据是静止模长与 Datasheet Table 7，与本文件无关。
 */

/* ── IMU 轴 → 屏幕轴的映射 ──────────────────────────────────
 * 下面四个常量是**本 demo 要验的对象**，不是已知量。当前取值是按
 * 「IMU 的 x/y 与屏幕 x/y 同向」这个最朴素的猜测填的，没有资料支持 ——
 * 官方 wiki 与 QMI8658C Datasheet 都没有印这块板上芯片的贴装方向。
 *
 * 加速度计静止时读到的是**比力**，方向与重力相反：平放时朝上的那根轴读 +1g。
 * 所以小球受到的屏幕坐标加速度是 **-(映射后的读数)**，负号在 step() 里。
 *
 * 实测滚错了就改这四个数，改完在 CHANGELOG 记一笔实测结论 ——
 * 那时它才从「猜测」变成「[OK] 实机确认」。在此之前**不许**把
 * 「方向已验证」写进任何文档。 */
#define AXIS_X_FROM_AY   0    /* 1 = 屏幕 x 取 IMU 的 y 轴（即 x/y 对调） */
#define AXIS_X_SIGN    (+1)
#define AXIS_Y_SIGN    (+1)
#define AXIS_SWAP       AXIS_X_FROM_AY

/* 观感常量，纯手调，无物理含义 */
#define GRAVITY_PX_S2   900.0f   /* 1g 对应的屏幕加速度 */
#define RESTITUTION     0.55f    /* 撞墙后保留的速度比例 */
#define DAMPING         0.995f   /* 每帧速度衰减，防止永动 */
#define FRAME_MS        20       /* 50fps；再快 I2C 读 IMU 会成为瓶颈 */
#define BALL_R          6
#define BALL_MAX        12
#define SPAWN_MIN_DIST  14       /* 拖动时两球的最小间距，防止连成一条实心线 */

typedef struct {
    bool  live;
    float x, y, vx, vy;
    uint16_t color;
} ball_t;

static ball_t   s_balls[BALL_MAX];
static uint8_t  s_next = 0;      /* 环形覆盖：满了就顶掉最老的那颗 */
static bool     s_active = false;

static const uint16_t k_colors[] = {
    TFT_CYAN, TFT_YELLOW, TFT_MAGENTA, TFT_GREEN, TFT_ORANGE, TFT_WHITE,
};

bool bsp_demo_gravity_active(void) { return s_active; }

static void draw_ball(const ball_t* b, uint16_t color)
{
    lcd.fillCircle((int)b->x, (int)b->y, BALL_R, color);
}

static void spawn(float x, float y)
{
    /* 离已有小球太近就不生成 —— 手指拖过屏幕时每 20ms 一颗会连成实心线，
     * 而「哪颗球往哪边滚」是本 demo 的判据，判据得看得见才算数。 */
    for (int i = 0; i < BALL_MAX; i++) {
        if (!s_balls[i].live) continue;
        const float dx = s_balls[i].x - x, dy = s_balls[i].y - y;
        if (dx * dx + dy * dy < SPAWN_MIN_DIST * SPAWN_MIN_DIST) return;
    }

    ball_t* b = &s_balls[s_next];
    if (b->live) draw_ball(b, TFT_BLACK);      /* 顶掉最老的那颗，先擦掉 */

    b->live  = true;
    b->x     = x;
    b->y     = y;
    b->vx    = 0;
    b->vy    = 0;
    b->color = k_colors[s_next % (sizeof(k_colors) / sizeof(k_colors[0]))];
    draw_ball(b, b->color);

    s_next = (uint8_t)((s_next + 1) % BALL_MAX);
}

void bsp_demo_gravity_toggle(void)
{
    s_active = !s_active;

    if (s_active) {
        for (int i = 0; i < BALL_MAX; i++) s_balls[i].live = false;
        s_next = 0;
        lcd.fillScreen(TFT_BLACK);
        bsp_ui_status(0, "GRAVITY DEMO");
        bsp_ui_status(1, "tap=ball tilt=roll");
        bsp_ui_status(2, "BOOT=exit");
        Serial.println("[demo] 重力小球：点屏幕生成小球，倾斜板子看它往哪边滚。");
        Serial.println("[demo] 判据 = 小球滚的方向与板子倾斜的方向一致。");
        Serial.println("[demo] ⚠️ 滚错方向说明 IMU 轴映射错（触摸坐标 v0.14.0 已单独验过）。");
        Serial.println("[demo] 再按 BOOT 退出。退出后屏幕内容不恢复，复位即可。");
    } else {
        lcd.fillScreen(TFT_BLACK);
        bsp_ui_status(0, "demo off, reset to");
        bsp_ui_status(1, "see selftest again");
        Serial.println("[demo] 退出重力小球。");
    }
}

void bsp_demo_gravity_step(void)
{
    static uint32_t last = 0;
    static uint32_t log_last = 0;

    if (!s_active) return;
    if (millis() - last < FRAME_MS) return;
    const float dt = (millis() - last) / 1000.0f;
    last = millis();

    /* ① 触摸：手指在哪就在哪生成小球 */
    bsp_touch_point_t p;
    if (bsp_touch_ready() && bsp_touch_read(&p)) {
        /* 夹到边界内侧，否则贴边生成的球一半在屏外，看不出滚没滚 */
        float x = p.x, y = p.y;
        if (x < BALL_R) x = BALL_R;
        if (y < BALL_R) y = BALL_R;
        if (x > BSP_LCD_W - 1 - BALL_R) x = BSP_LCD_W - 1 - BALL_R;
        if (y > BSP_LCD_H - 1 - BALL_R) y = BSP_LCD_H - 1 - BALL_R;
        spawn(x, y);
    }

    /* ② 姿态：读一次加速度，换算成屏幕坐标下的重力方向 */
    bsp_imu_raw_t raw;
    float gx = 0, gy = 0;
    const bool imu_ok = bsp_imu_ready() && bsp_imu_read(&raw);

    if (imu_ok) {
        const float ax_g = (float)raw.ax / BSP_QMI8658_ACC_LSB_PER_G;
        const float ay_g = (float)raw.ay / BSP_QMI8658_ACC_LSB_PER_G;

        /* 负号：加速度计读的是比力，方向与重力相反（见文件头） */
#if AXIS_SWAP
        gx = -AXIS_X_SIGN * ay_g * GRAVITY_PX_S2;
        gy = -AXIS_Y_SIGN * ax_g * GRAVITY_PX_S2;
#else
        gx = -AXIS_X_SIGN * ax_g * GRAVITY_PX_S2;
        gy = -AXIS_Y_SIGN * ay_g * GRAVITY_PX_S2;
#endif
    }

    /* 每秒一行，供串口留档。**这是本 demo 唯一的机器可读输出** ——
     * 「往哪边滚」靠眼睛，但滚错时要回答「固件以为低处在哪」，得有这行数。
     * 屏幕上的现象与这行数对不上，说明错在渲染不在 IMU。
     *
     * ⚠️ **读失败时也要打。** 初版把这行放在 `if (imu_ok)` 里面，于是
     * IMU 读不到 = 一个字节都不输出 = 与「demo 没进」「板子没跑」三种情况
     * 在串口上长得一模一样。球不动的时候，最需要分开的正是这三种。
     * 这是本仓库反复栽的同一个跟头的又一形态：**沉默不是信息。** */
    if (millis() - log_last >= 1000) {
        log_last = millis();
        if (imu_ok) {
            Serial.printf("[demo] a=%+5d,%+5d,%+5d LSB -> 屏幕重力 %+6.0f,%+6.0f px/s2 | 球 %d\n",
                          raw.ax, raw.ay, raw.az, gx, gy, s_next);
        } else {
            Serial.printf("[demo] IMU 读失败 (ready=%d) —— 球不会动，但 demo 在跑 | 球 %d\n",
                          bsp_imu_ready() ? 1 : 0, s_next);
        }
    }

    /* ③ 积分 + 边界反弹 */
    const float x_max = BSP_LCD_W - 1 - BALL_R;
    const float y_max = BSP_LCD_H - 1 - BALL_R;

    for (int i = 0; i < BALL_MAX; i++) {
        ball_t* b = &s_balls[i];
        if (!b->live) continue;

        const int old_x = (int)b->x, old_y = (int)b->y;

        b->vx = (b->vx + gx * dt) * DAMPING;
        b->vy = (b->vy + gy * dt) * DAMPING;
        b->x += b->vx * dt;
        b->y += b->vy * dt;

        if (b->x < BALL_R) { b->x = BALL_R; b->vx = -b->vx * RESTITUTION; }
        if (b->y < BALL_R) { b->y = BALL_R; b->vy = -b->vy * RESTITUTION; }
        if (b->x > x_max)  { b->x = x_max;  b->vx = -b->vx * RESTITUTION; }
        if (b->y > y_max)  { b->y = y_max;  b->vy = -b->vy * RESTITUTION; }

        /* 只在整像素位置真的变了时重画。不变也重画会让静止的球一直闪，
         * 而「静止」本身是判据的一半 —— 板子放平时球就该不动。 */
        if ((int)b->x != old_x || (int)b->y != old_y) {
            ball_t old = *b;
            old.x = old_x;
            old.y = old_y;
            draw_ball(&old, TFT_BLACK);
            draw_ball(b, b->color);
        }
    }
}
