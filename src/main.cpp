/**
 * Waveshare ESP32-S3-LCD-0.85 — 板级自检 / BSP 演示
 *
 * 流程：
 *   1. 显示屏标定图（确认 GC9107 几何参数无误，约 3 秒）
 *   2. 自动自检：PSRAM / Flash / I2C / SD / WiFi / 电池
 *   3. 交互按键测试
 *   4. 循环显示运行状态
 *
 * 所有引脚与参数取自 lib/bsp/bsp_pins.h —— 那是全项目唯一真值来源。
 * 验证状态与标定过程见 docs/hardware_config.md。
 */
#include <Arduino.h>
#include "bsp_board.h"
#include "bsp_display.h"
#include "bsp_selftest.h"

void setup()
{
    bsp_board_init();      // 必须第一句：拉高电源锁存
    bsp_display_init();

    Serial.begin(115200);
    uint32_t t0 = millis();
    while (!Serial && millis() - t0 < 2000) delay(10);   // 等 USB CDC，但不死等

    // 1. 显示屏标定图
    bsp_display_calibration_pattern();
    delay(3000);

    // 2. 自动检测项
    bsp_selftest();
    delay(6000);       // 留时间看清屏幕上的自检结果
}

void loop()
{
    // 3. 实时按键监视：常驻，随时按随时有反馈（不再是开机后限时几秒）
    bsp_button_monitor();

    // 底部状态行
    static uint32_t last = 0;
    if (millis() - last > 500) {
        last = millis();
        lcd.setTextSize(1);
        lcd.setTextColor(TFT_WHITE, TFT_BLACK);
        lcd.setCursor(4, 104);
        lcd.printf("up %lus  ", millis() / 1000);
        lcd.setCursor(4, 114);
        lcd.printf("psram %uk ", (unsigned)(ESP.getFreePsram() / 1024));
    }
}
