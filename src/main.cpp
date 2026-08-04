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
#include "bsp_audio.h"
#include "bsp_led.h"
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

    // 2. 自动检测项（内含 ES8311 初始化）
    bsp_selftest();

    // 3. 提示音：确认扬声器通路真的响
    if (bsp_audio_ready()) {
        bsp_audio_beep_startup();
    }

    // 4. 跑灯：逐颗点亮可数出实际灯珠数，再跑三原色确认颜色顺序
    bsp_led_selftest_sweep();

    delay(5000);       // 留时间看清屏幕上的自检结果
}

void loop()
{
    // 5. 实时按键监视：常驻，随时按随时有反馈（不再是开机后限时几秒）
    bsp_button_monitor();

    // 6. 麦克风电平条：对着麦克风说话应明显冲高
    bsp_mic_meter();

    // 慢速彩虹跑马灯，兼作"程序还活着"的指示
    static uint32_t led_last = 0;
    if (millis() - led_last > 60) {
        led_last = millis();
        bsp_led_rainbow_step();
    }

    // KEY 键重放提示音，方便反复听
    static bool key_prev = false;
    bool key_now = bsp_button_pressed(BSP_BTN_KEY);
    if (key_now && !key_prev && bsp_audio_ready()) {
        bsp_audio_tone(1000, 250);
    }
    key_prev = key_now;

    // 7. 长按 PWR 2 秒关机 —— 同时验证电源锁存 GPIO2 的关断方向
    static uint32_t pwr_down_at = 0;
    if (bsp_button_pressed(BSP_BTN_PWR)) {
        if (pwr_down_at == 0) pwr_down_at = millis();
        else if (millis() - pwr_down_at > 2000) {
            lcd.fillScreen(TFT_BLACK);
            lcd.setTextColor(TFT_RED, TFT_BLACK);
            lcd.setCursor(20, 56);
            lcd.setTextSize(2);
            lcd.print("BYE");
            bsp_led_clear();
            delay(400);
            bsp_power_off();      // 拉低锁存：电池供电时会真正断电
            delay(2000);          // 插着 USB 不会断，这里等一下再恢复显示
            pwr_down_at = 0;
            lcd.setTextSize(1);
            lcd.fillScreen(TFT_BLACK);
            lcd.setCursor(2, 56);
            lcd.print("USB powered:\nlatch off has\nno effect");
            delay(1500);
        }
    } else {
        pwr_down_at = 0;
    }

    // 底部状态行：电池实时状态（拔掉 USB 后靠它确认还在电池上跑）
    static uint32_t last = 0;
    if (millis() - last > 500) {
        last = millis();
        lcd.setTextSize(1);
        lcd.setTextColor(TFT_WHITE, TFT_BLACK);
        lcd.setCursor(2, 116);
        lcd.printf("%lus %umV %d%% c%d ",
                   millis() / 1000,
                   (unsigned)bsp_battery_mv(),
                   bsp_battery_level(),
                   digitalRead(BSP_CHARGE_STAT) == LOW ? 1 : 0);
    }
}
