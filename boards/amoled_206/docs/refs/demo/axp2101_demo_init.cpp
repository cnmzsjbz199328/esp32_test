// 摘自 official Demo repo waveshareteam/ESP32-S3-Touch-AMOLED-2.06
// examples/arduino/05_LVGL_AXP2101_ADC_Data/05_LVGL_AXP2101_ADC_Data.ino
// 官方 AXP2101 (I2C 0x34, SDA15/SCL14) 初始化与 ADC 开启序列

#include <Arduino.h>
#include <Wire.h>
#define XPOWERS_CHIP_AXP2101
#include "XPowersLib.h"

static XPowersAXP2101 power;

void official_demo_axp2101_init(void) {
  Wire.begin(15, 14);

  if (!power.begin(Wire, AXP2101_SLAVE_ADDRESS, 15, 14)) {
    Serial.println("AXP2101 initialization failed!");
    return;
  }

  power.disableIRQ(XPOWERS_AXP2101_ALL_IRQ);
  power.setChargeTargetVoltage(XPOWERS_AXP2101_CHG_VOL_4V2);
  power.clearIrqStatus();
  power.enableIRQ(XPOWERS_AXP2101_PKEY_SHORT_IRQ);

  // ADC Enable
  power.enableTemperatureMeasure();
  power.enableBattDetection();
  power.enableVbusVoltageMeasure();
  power.enableBattVoltageMeasure();
  power.enableSystemVoltageMeasure();
}
