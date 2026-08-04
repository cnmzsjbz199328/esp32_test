/**
 * Waveshare ESP32-S3-LCD-0.85 (GC9107 128x128) 显示参数标定程序
 *
 * ✅ 已实机标定完成（2026-08-04）：offset_x=0, offset_y=32, invert=false
 *    完整推导过程见 docs/hardware_config.md
 *
 * 注意：官方文档/Demo 的 offset_x=2, offset_y=1 在 LovyanGFX 下是错的，
 *      那是给官方驱动 MADCTL=0xC8（180°翻转）用的、从 GRAM 另一端反着数的值。
 *      用错会同时出现「底部 32 行雪花」+「左 2 列雪花、右 2 列被挤出屏幕」。
 *
 * 本画面为标定图，保留用于换板/换库后快速复验：
 *   - 每条边最外面 4 像素 = 红→绿→蓝→黄，看最外侧颜色即知被切掉几像素
 *     （红=0 正好、绿=1、蓝=2、黄=3；出现彩色雪花则说明该方向 offset 过大）
 *   - 左上白方块 = 方向标记，白色十字 = 中心
 *   - 正确表现：四边最外侧全为红色，无任何雪花
 */
#include <Arduino.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

// ===== 电源锁存引脚（关键！）=====
#define PIN_PWR_LATCH 2   // 拉高 = 保持电源；拉低 = 关机

// ===== LCD 引脚（官方 Demo 确认值）=====
#define PIN_SCLK  38
#define PIN_MOSI  39
#define PIN_DC    45
#define PIN_RST   40
#define PIN_CS    21
#define PIN_BL    46

class LGFX : public lgfx::LGFX_Device {
    lgfx::Panel_GC9107 _panel_instance;
    lgfx::Bus_SPI      _bus_instance;
public:
    LGFX() {
        {
            auto cfg = _bus_instance.config();
            cfg.spi_host   = SPI2_HOST;
            cfg.spi_mode   = 0;
            cfg.freq_write = 40000000;
            cfg.pin_sclk   = PIN_SCLK;
            cfg.pin_mosi   = PIN_MOSI;
            cfg.pin_miso   = -1;
            cfg.pin_dc     = PIN_DC;
            _bus_instance.config(cfg);
            _panel_instance.setBus(&_bus_instance);
        }
        {
            auto cfg = _panel_instance.config();
            cfg.pin_cs        = PIN_CS;
            cfg.pin_rst       = PIN_RST;
            cfg.memory_width  = 132;   // GC9107 GRAM 列数
            cfg.memory_height = 160;   // GC9107 GRAM 行数
            cfg.panel_width   = 128;
            cfg.panel_height  = 128;
            // 关键 1：128 行面板在 160 行 GRAM 中的窗口是 **第 32~159 行**，
            // 所以 offset_y 必须是 32，不是官方文档写的 1。
            // 实测依据：offset_y=1 时画面上移 31~32 行、底部 32 行雪花；
            //           offset_rotation=2 (rowstart=160-128-1=31) 时同样上移 ~31 行。
            // 两次实验都指向 rowstart_正确 - rowstart_当前 ≈ 31，即 offset_y = 32。
            // 且 32 在两个方向上自洽：不翻转 rowstart=32，翻转 rowstart=160-(128+32)=0。
            // 横向同理：面板窗口是 GRAM 第 0~127 列，offset_x 必须是 0（不是文档的 2）。
            // 实测依据：offset_x=2 时左边 2 列是未写入的 GRAM 雪花，
            //           右边标尺最外侧是蓝色（=被切掉 2 像素，红/绿跑到屏幕外）。
            cfg.offset_x      = 0;
            cfg.offset_y      = 32;

            // 关键 2：GC9107 的初始化表本身已是正常极性，这里再置 true 会多反一次，
            // 于是出现“红变洋红、绿变黄”的现象。
            cfg.invert        = false;
            cfg.rgb_order     = false;  // false = BGR（GC9107 原生）
            _panel_instance.config(cfg);
        }
        setPanel(&_panel_instance);
    }
};

LGFX lcd;

void setup() {
    // === 1. 电源锁存：必须在最开始拉高，否则断USB后断电 ===
    pinMode(PIN_PWR_LATCH, OUTPUT);
    digitalWrite(PIN_PWR_LATCH, HIGH);

    // === 2. 背光 ===
    pinMode(PIN_BL, OUTPUT);
    digitalWrite(PIN_BL, HIGH);

    // === 3. 初始化显示屏（MADCTL / INVOFF 由库按上面的 config 下发，不要手写）===
    lcd.init();
    lcd.setRotation(0);

    // === 4. 全屏刷黑 ===
    lcd.fillScreen(TFT_BLACK);
    delay(200);

    // === 5. 像素标尺：每条边最外面 4 个像素用固定颜色序列 红→绿→蓝→黄 ===
    // 从边缘往里数，第 0/1/2/3 像素分别是 红/绿/蓝/黄。
    // 看最外侧露出来的是哪个颜色，就知道这条边被切掉了几个像素：
    //   红在最外 = 正好；绿在最外 = 切了 1；蓝在最外 = 切了 2；黄在最外 = 切了 3。
    static const uint16_t RULER[4] = { TFT_RED, TFT_GREEN, TFT_BLUE, TFT_YELLOW };

    for (int i = 0; i < 4; i++) {
        // 上/下边：画在屏幕中间一段，避开四角互相干扰
        lcd.drawFastHLine(24,       i, 80, RULER[i]);   // 上边，第 i 行
        lcd.drawFastHLine(24, 127 - i, 80, RULER[i]);   // 下边，第 i 行
        // 左/右边
        lcd.drawFastVLine(      i, 24, 80, RULER[i]);   // 左边，第 i 列
        lcd.drawFastVLine(127 - i, 24, 80, RULER[i]);   // 右边，第 i 列
    }

    lcd.fillRect(8, 8, 10, 10, TFT_WHITE);        // 左上方向标记（白方块）

    lcd.drawFastHLine(0, 64, 128, TFT_WHITE);     // 中心十字
    lcd.drawFastVLine(64, 0, 128, TFT_WHITE);
}

void loop() {
    // 静止不动，保持诊断画面
    delay(1000);
}
