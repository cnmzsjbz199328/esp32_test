/**
 * bsp_pins.h — Waveshare ESP32-S3-Touch-LCD-1.54 引脚与硬件参数总表
 *
 * 这是本板唯一的引脚真值来源。新写任何代码都从这里取值，不要再抄文档。
 *
 * 【状态标记】
 *   [OK]     实机烧录验证通过，可直接信任
 *   [REF]    抄自官方 Arduino 示例（waveshareteam/ESP32-S3-Touch-LCD-1.54），未实测
 *   [DOC]    仅来自 Waveshare 文档，未实测，可信度最低
 *
 * ⚠️ v0.1.0 曾把 LCD 引脚记为 SCLK=4 / CS=5 / MOSI=6 / DC=7 / RST=8 / BL=15，
 *    并声称来自「Wiki section 3」。该 wiki 页的引脚定义只有一张图片、没有文本表，
 *    那组数字无从核对，且 GPIO4/5 实为按键。v0.2.0 已整体替换，详见 docs/SOURCES.md §4.1。
 */
#pragma once

#include <driver/spi_master.h>

// ============================================================================
// LCD — ST7789 240x240, 4线 SPI（v0.3.0 实机点亮 + 标定图判读，整组转 [OK]）
// ============================================================================
#define BSP_PIN_LCD_SCLK    38   // [OK] 标定图正常，显示链路整体验证
#define BSP_PIN_LCD_MOSI    39   // [OK] 标定图正常，显示链路整体验证
#define BSP_PIN_LCD_MISO    -1   // [OK] 只写不接，实机无需读回
#define BSP_PIN_LCD_DC      45   // [OK] 标定图正常，显示链路整体验证
#define BSP_PIN_LCD_RST     40   // [OK] 标定图正常，显示链路整体验证
#define BSP_PIN_LCD_CS      21   // [OK] 标定图正常，显示链路整体验证
#define BSP_PIN_LCD_BL      46   // [OK] 高电平点亮，实机屏幕亮起
#define BSP_LCD_SPI_HOST    SPI2_HOST // [OK] 随显示链路整体验证
#define BSP_LCD_SPI_FREQ    40000000 // [OK] 该频率下实机无花屏，未上探极限

// --- ST7789 面板/GRAM 几何 ---
#define BSP_LCD_W           240  // [OK] 自检 LCD 项报 240x240
#define BSP_LCD_H           240  // [OK] 自检 LCD 项报 240x240
#define BSP_LCD_MEM_W       240  // [DOC] ST7789 GRAM 240x320，rotation 0 下未被检验
#define BSP_LCD_MEM_H       320  // [DOC] ST7789 GRAM 240x320，rotation 0 下未被检验
#define BSP_LCD_OFFSET_X    0    // [OK] 标定图四色边框贴满四边，无平移
#define BSP_LCD_OFFSET_Y    0    // [OK] 标定图四色边框贴满四边，无平移
#define BSP_LCD_INVERT      true // [OK] 标定图未反色，改 false 会整体反色
#define BSP_LCD_RGB_ORDER   false// [OK] 标定图红绿蓝顺序正确，false = BGR

// ============================================================================
// I2C — 共享传感器/编解码器总线
//
// ⚠️ 这不是触摸专用总线。v0.2.0 曾命名为 BSP_PIN_TP_SDA/SCL，属误判：
//    实机扫描在这条总线上找到 4 个地址，且**没有** CST816。详见 SOURCES.md §4.5。
// ============================================================================
#define BSP_PIN_I2C_SDA     42   // [OK] 扫描到 4 个设备，引脚确认
#define BSP_PIN_I2C_SCL     41   // [OK] 扫描到 4 个设备，引脚确认
#define BSP_I2C_FREQ        400000 // [OK] 该频率下扫描正常

// 以下只断言「该地址上有设备应答」，器件身份是按官方示例目录推断的，未读 ID 寄存器。
// 要坐实身份必须读各自的 chip-id 寄存器，那要等驱动接上。
#define BSP_I2C_ADDR_DEV0   0x18 // [OK] 扫描在线，疑似 ES8311，身份未证
#define BSP_I2C_ADDR_DEV1   0x40 // [OK] 扫描在线，疑似 ES7210，身份未证
#define BSP_I2C_ADDR_DEV2   0x6A // [OK] 扫描在线，疑似 QMI8658，身份未证
#define BSP_I2C_ADDR_DEV3   0x6B // [OK] 扫描在线，疑似 QMI8658，身份未证

// ============================================================================
// 触摸 — CST816（v0.2.0 扫描未找到，怀疑是复位脚未释放，本版已在自检中先拉高）
// ============================================================================
#define BSP_PIN_TP_INT      48   // [REF] 官方示例 09_lvgl_arduino_v9
#define BSP_PIN_TP_RST      47   // [REF] 官方示例 09_lvgl_arduino_v9

// ============================================================================
// 按键（均为低电平有效，需 INPUT_PULLUP）
//
// 空闲电平已实测为高（自检 Btn 项 idle B1 K1 P1），但**逐个按下尚未验证**，
// 所以仍是 [REF]：空闲为高只能证明脚上有上拉，不能证明它接的是按键。
// ============================================================================
#define BSP_PIN_BTN_BOOT    0    // [REF] 官方示例 02_button_example 的 PIN_INPUT1
#define BSP_PIN_BTN_KEY     5    // [REF] 官方示例 02_button_example 的 PIN_INPUT2
#define BSP_PIN_BTN_PWR     4    // [REF] 官方示例 02_button_example 的 PIN_INPUT3
