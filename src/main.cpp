/**
 * 最小诊断程序
 * 目的1：修复电源锁存（GPIO2 拉高 → 断USB后可自供电）
 * 目的2：用颜色分格定位屏幕噪点的准确行区间
 *
 * 屏幕分4个区域，每区32行，颜色不同：
 *   行  0-31  → 红色
 *   行 32-63  → 绿色
 *   行 64-95  → 蓝色
 *   行 96-127 → 黄色
 *
 * 观察：噪点出现在哪个颜色的区域内？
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
            cfg.memory_width  = 132;
            cfg.memory_height = 160;
            cfg.panel_width   = 128;
            cfg.panel_height  = 128;
            cfg.offset_x      = 2;
            cfg.offset_y      = 1;
            cfg.invert        = true;   // IPS 面板需要反色
            cfg.rgb_order     = false;  // BGR 顺序（GC9107 原生）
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

    // === 3. 初始化显示屏 ===
    lcd.init();

    // === 关键修正：强制写入与官方 Arduino_GC9107 驱动一致的 MADCTL ===
    // 官方 rotation=0: MY | MX | BGR = 0x80 | 0x40 | 0x08 = 0xC8
    lcd.startWrite();
    lcd.writeCommand(0x36); // MADCTL
    lcd.writeData(0xC8);    // MY | MX | BGR
    lcd.endWrite();

    lcd.setRotation(0);

    // === 4. 先全屏刷黑，等200ms ===
    lcd.fillScreen(TFT_BLACK);
    delay(200);

    // === 5. 分4个色块（每块32行），直接用 fillRect ===
    lcd.fillRect(0,   0, 128, 32, TFT_RED);     // 行 0-31
    lcd.fillRect(0,  32, 128, 32, TFT_GREEN);   // 行 32-63
    lcd.fillRect(0,  64, 128, 32, TFT_BLUE);    // 行 64-95
    lcd.fillRect(0,  96, 128, 32, TFT_YELLOW);  // 行 96-127

    // === 6. 在每个分界线上画白色细线标记 ===
    lcd.drawFastHLine(0,  32, 128, TFT_WHITE);
    lcd.drawFastHLine(0,  64, 128, TFT_WHITE);
    lcd.drawFastHLine(0,  96, 128, TFT_WHITE);
}

void loop() {
    // 静止不动，保持诊断画面
    delay(1000);
}