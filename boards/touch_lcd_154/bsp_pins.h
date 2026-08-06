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
 * v0.7.0 起，官方 wiki 的 Pinout Definition 表已完整入档（docs/SOURCES.md §1 #5）。
 * 全部 [OK] 项已与该表逐行交叉核对，无一冲突 —— 两个独立来源互相印证。
 */
#pragma once

#include <driver/spi_master.h>

// ============================================================================
// LCD — ST7789 240x240, 4线 SPI
// 官方表：IO21 LCD_CS / IO38 LCD_CLK / IO39 LCD_DIN / IO40 LCD_RST
//         IO45 LCD_DC / IO46 LCD_BL —— 与实机验证结果完全一致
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
// 官方 wiki：控制器 GRAM 为 240x320，屏本身 240(H)x240(V)，「内部 RAM 未被用满」
#define BSP_LCD_W           240  // [OK] 自检 LCD 项报 240x240
#define BSP_LCD_H           240  // [OK] 自检 LCD 项报 240x240
#define BSP_LCD_MEM_W       240  // [DOC] wiki 称 GRAM 240x320，rotation 0 下未被检验
#define BSP_LCD_MEM_H       320  // [DOC] wiki 称 GRAM 240x320，rotation 0 下未被检验
#define BSP_LCD_OFFSET_X    0    // [OK] 标定图四色边框贴满四边，无平移
#define BSP_LCD_OFFSET_Y    0    // [OK] 标定图四色边框贴满四边，无平移
#define BSP_LCD_INVERT      true // [OK] 标定图未反色，改 false 会整体反色
#define BSP_LCD_RGB_ORDER   false// [OK] 标定图红绿蓝顺序正确，false = BGR

// ============================================================================
// I2C — 触摸 / 编解码器 / IMU 共用一条总线
// 官方表 IO41/IO42 一格里同时写着 TP_SCL、CODEC_SCL、IMU_SCL、SCL，确认共用
// ============================================================================
#define BSP_PIN_I2C_SDA     42   // [OK] 扫描到 4 个设备，引脚确认
#define BSP_PIN_I2C_SCL     41   // [OK] 扫描到 4 个设备，引脚确认
#define BSP_I2C_FREQ        400000 // [OK] 该频率下扫描正常

// 地址为实机三遍扫描稳定命中；器件身份取自官方板载资源清单（§1 #5），
// 但**仍未读任何 chip-id** —— 两个来源指向同一结论不等于寄存器级证实。
#define BSP_ES8311_ADDR     0x18 // [OK] 三遍稳定在线，wiki 载明为 ES8311
// v0.11.0：ES8311 手册入档，chip-id 终于有了**期望值**。在此之前自检只能
// 把 0xFD/0xFE 的读数原样打印（「读出来了」），不敢判 PASS（没做到「认出来了」）。
#define BSP_ES8311_CHIP_ID1 0x83 // [REF] ES8311 Datasheet REGISTER 0XFD - CHIP, DEFAULT 1000 0011: CHIP_ID1 = 0x83
#define BSP_ES8311_CHIP_ID2 0x11 // [REF] ES8311 Datasheet REGISTER 0XFE - CHIP, DEFAULT 0001 0001: CHIP_ID2 = 0x11
#define BSP_ES7210_ADDR     0x40 // [OK] 三遍稳定在线，wiki 载明为 ES7210
#define BSP_QMI8658_ADDR    0x6B // [OK] 三遍稳定在线，wiki 载明为 QMI8658

// ============================================================================
// 触摸 — CST816
// ============================================================================
#define BSP_PIN_TP_RST      47   // [OK] 拉高后 0x15 才应答，复位脚身份确认
#define BSP_PIN_TP_INT      48   // [DOC] 官方表 IO48 TP_INT，中断未被使用或验证
#define BSP_CST816_ADDR     0x15 // [OK] 释放复位后三遍稳定应答 + CST816S Datasheet: 7-bit device address 0x15
// CST816S 有身份寄存器 ChipID@0xA7 / ProjID@0xA8 / FwVersion@0xA9（寄存器声明书已入档），
// 但**手册没有印出 ChipID 的期望值** —— 与 ES8311 不同，这里只能读不能判。

// ============================================================================
// 按键（均为低电平有效，需 INPUT_PULLUP）
// 官方表：IO0 KEY_MINUS / IO4 KEY_PLUS / IO5 KEY_PWR
// 外壳丝印是「+/KEY」「PWR」「BOOT/-」—— BOOT 键兼作减号键
// ============================================================================
#define BSP_PIN_BTN_BOOT    0    // [OK] 实测：物理 BOOT 键 = GPIO0，官方名 KEY_MINUS
#define BSP_PIN_BTN_KEY     4    // [OK] 实测：物理 KEY 键 = GPIO4，官方名 KEY_PLUS
#define BSP_PIN_BTN_PWR     5    // [OK] 实测：物理 PWR 键 = GPIO5，官方名 KEY_PWR

// ============================================================================
// 电源 / 电池 —— v0.7.0 从官方表新增，此前本板一直以为「无电池」
// ⚠️ BAT_EN 与 0.85 板的电源锁存(GPIO2)同位置同用途，很可能也必须尽早拉高，
//    否则电池供电会立刻断电。尚未用电池实测。
// ============================================================================
#define BSP_PIN_BAT_ADC     1    // [DOC] 官方表 IO1 BAT_ADC
#define BSP_PIN_BAT_EN      2    // [DOC] 官方表 IO2 BAT_EN，疑为电源锁存
#define BSP_PIN_CHARGE_STAT 3    // [DOC] 官方表 IO3 CHG_STAT
// 原理图确认: VBAT - R27(200K) - BAT_ADC - R32(100K) - GND，上臂 R27、下臂 R32 [REF]
#define BSP_BAT_ADC_RATIO   3.0f // [REF] 原理图上臂 R27(200K) + 下臂 R32(100K)，(200K+100K)/100K = 3.0

// ============================================================================
// 音频 — ES8311 放音 + ES7210 双麦 + NS4150B 功放
// v0.7.0 从官方表新增。引脚与 0.85 板完全一致，但**本板未做任何音频实测**。
// ============================================================================
#define BSP_PIN_PA_CTRL     7    // [DOC] 官方表 IO7 PA_CTRL
#define BSP_PIN_I2S_MCLK    8    // [DOC] 官方表 IO8 I2S_MCLK
#define BSP_PIN_I2S_BCLK    9    // [DOC] 官方表 IO9 I2S_SCLK
#define BSP_PIN_I2S_LRCK    10   // [DOC] 官方表 IO10 I2S_LRCK
#define BSP_PIN_I2S_DIN     11   // [DOC] 官方表 IO11 I2S_ASDOUT，编解码器 -> ESP32
#define BSP_PIN_I2S_DOUT    12   // [DOC] 官方表 IO12 I2S_DSDIN，ESP32 -> 编解码器

// ============================================================================
// IMU — QMI8658 六轴
// ============================================================================
#define BSP_PIN_IMU_INT     6    // [DOC] 官方表 IO6 IMU_INT

// ============================================================================
// Micro SD — SD_MMC 4-bit (SDIO)，不是 SPI
// v0.7.0 从官方表新增，引脚与 0.85 板一致，本板未做任何 SD 实测。
// ============================================================================
#define BSP_PIN_SD_D2       13   // [DOC] 官方表 IO13 SD_D2
#define BSP_PIN_SD_D3       14   // [DOC] 官方表 IO14 SD_D3
#define BSP_PIN_SD_CMD      15   // [DOC] 官方表 IO15 SD_CMD
#define BSP_PIN_SD_CLK      16   // [DOC] 官方表 IO16 SD_CLK
#define BSP_PIN_SD_D0       17   // [DOC] 官方表 IO17 SD_D0
#define BSP_PIN_SD_D1       18   // [DOC] 官方表 IO18 SD_D1
