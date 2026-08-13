#include <Arduino.h>
#include <string.h>
#include <BluetoothSerial.h>
#include "bsp.h"
#include "bsp_pins.h"

void test_flash(void);
void test_wifi(void);

/* 用户提供的 esptool 输出（COM14, MAC 20:9b:a9:73:fa:30）作为对照，
 * 不是本项判据 —— 判据是固件自己读到的值，两者对不上要报出来看，不能只信一边。 */
static void test_chip_identity(void)
{
    const bool is_esp32 = ESP.getChipModel() && strncmp(ESP.getChipModel(), "ESP32", 5) == 0;
    bsp_selftest_report(is_esp32 ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "Chip", "%s rev%d @ %dMHz, cores=%d",
                        ESP.getChipModel(), ESP.getChipRevision(),
                        ESP.getCpuFreqMHz(), ESP.getChipCores());
}

static void test_boot_button(void)
{
    pinMode(BSP_PIN_BTN_BOOT, INPUT_PULLUP);
    const int idle = digitalRead(BSP_PIN_BTN_BOOT);
    bsp_selftest_report(idle == HIGH ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "BOOT", "GPIO%d idle=%d, press test in loop",
                        BSP_PIN_BTN_BOOT, idle);
}

/* 只测「Classic BT 栈能不能起来」，不做配对/连接 —— 那是下一轮 SPP/A2DP
 * 任务的事，需要真实音箱在场逐轮判读，不适合塞进无人值守的自检。 */
static void test_bt_classic_available(void)
{
    BluetoothSerial serial_bt;
    const bool ok = serial_bt.begin(BSP_BOARD_ID);
    bsp_selftest_report(ok ? BSP_SELFTEST_PASS : BSP_SELFTEST_FAIL,
                        "BT-Classic", "begin(\"%s\")=%s", BSP_BOARD_ID, ok ? "OK" : "FAIL");
    if (ok) serial_bt.end();
}

/* LED 是否真的点亮只能人眼判读，自检本身跑不出结论，先记 WARN 占位，
 * 上电后在 docs/bringup_log.md 里补一条实测结果。 */
static void test_led_blink(void)
{
    bsp_selftest_report(BSP_SELFTEST_WARN, "LED",
                        "GPIO%d toggling in loop, judge by eye and record in docs/bringup_log.md",
                        BSP_PIN_LED);
}

void bsp_selftest_board_specific(void)
{
    test_chip_identity();
    test_flash();
    test_boot_button();
    test_led_blink();
    test_wifi();
    test_bt_classic_available();
}
