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
    delay(4000);

    // 3. 按键
    bsp_selftest_buttons();
    delay(1000);
}

void loop()
{
    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(0, 100);
    lcd.printf("up   %6lus\n", millis() / 1000);
    lcd.printf("heap %6u\n", (unsigned)ESP.getFreeHeap());
    lcd.printf("psram%6u\n", (unsigned)ESP.getFreePsram());
    delay(500);
}
