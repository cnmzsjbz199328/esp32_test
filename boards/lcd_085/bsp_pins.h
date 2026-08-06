/**
 * bsp_pins.h — Waveshare ESP32-S3-LCD-0.85 引脚与硬件参数总表
 *
 * 这是全项目唯一的引脚真值来源。新写任何代码都从这里取值，不要再抄文档。
 *
 * 【状态标记】
 *   [OK]     实机烧录验证通过，可直接信任
 *   [REF]    抄自官方 Arduino 示例（waveshareteam/ESP32-S3-LCD-0.85），未实测
 *   [DOC]    仅来自 Waveshare 文档，未实测，可信度最低
 *
 * 验证方法：烧录 bsp_selftest()，通过项转 [OK] 并同步更新 docs/hardware_config.md
 */
#pragma once

// ============================================================================
// LCD — GC9107 128x128, 4线 SPI
// ============================================================================
#define BSP_PIN_LCD_SCLK    38   // [OK]
#define BSP_PIN_LCD_MOSI    39   // [OK]
#define BSP_PIN_LCD_MISO    -1   // [OK] 只写，不接
#define BSP_PIN_LCD_DC      45   // [OK]
#define BSP_PIN_LCD_RST     40   // [OK]
#define BSP_PIN_LCD_CS      21   // [OK]
#define BSP_PIN_LCD_BL      46   // [OK] 高电平点亮
#define BSP_LCD_SPI_HOST    SPI2_HOST // [OK] 随显示链路整体验证（标定图正常）
#define BSP_LCD_SPI_FREQ    40000000 // [OK] 该频率下实机无花屏，未上探极限

// --- GC9107 面板/GRAM 几何（实机标定，切勿改成官方文档的 2/1）---
#define BSP_LCD_W           128  // [OK] 物理宽
#define BSP_LCD_H           128  // [OK] 物理高
#define BSP_LCD_MEM_W       132  // [OK] GRAM 列数
#define BSP_LCD_MEM_H       160  // [OK] GRAM 行数
#define BSP_LCD_OFFSET_X    0    // [OK] 面板窗口 = GRAM 第 0~127 列
#define BSP_LCD_OFFSET_Y    32   // [OK] 面板窗口 = GRAM 第 32~159 行 (160-128)
#define BSP_LCD_INVERT      false// [OK] 初始化表已是正常极性，true 会整体反色
#define BSP_LCD_RGB_ORDER   false// [OK] false = BGR

// ============================================================================
// 按键（均为低电平有效，需 INPUT_PULLUP）
// ============================================================================
#define BSP_PIN_BTN_BOOT    0    // [OK] 空闲上拉=1、按下=0 已实测
#define BSP_PIN_BTN_KEY     4    // [OK] 实测：物理 KEY 键 = GPIO4
#define BSP_PIN_BTN_PWR     5    // [OK] 实测：物理 PWR 键 = GPIO5
// ⚠️ Waveshare 文档把这两个写反了（文档称 KEY=5 / PWR=4）。
//    以上为按键监视器实机逐个按下确认的结果，以本文件为准。

// ============================================================================
// 电源 / 电池
// ============================================================================
#define BSP_PIN_PWR_LATCH   2    // [OK] OUTPUT，必须尽早拉高，否则电池供电会断电
#define BSP_PIN_BAT_ADC     1    // [OK] ADC1_CH0，官方 boards/lcd_085/docs/refs/demo/bsp_power_manager.c 确认
#define BSP_BAT_ADC_RATIO   3.0f // [OK] 官方源码即为 ×3.0，非估算值
#define BSP_PIN_CHARGE_STAT 3    // [OK] INPUT_PULLUP，低电平 = 正在充电

// ============================================================================
// I2C — ES8311 / ES7210 等编解码器的控制通道
// ============================================================================
#define BSP_PIN_I2C_SDA     42   // [OK] 扫描到设备，引脚确认
#define BSP_PIN_I2C_SCL     41   // [OK]
#define BSP_I2C_FREQ        400000 // [OK] 该频率下扫描到 0x18/0x40，通信正常
#define BSP_ES8311_ADDR     0x18 // [OK] 扫描确认在线（放音编解码器）
#define BSP_ES7210_ADDR     0x40 // [OK] 扫描确认在线（四麦阵列编解码器）

// ============================================================================
// I2S — ES8311 音频编解码 + NS4150 功放
// ============================================================================
#define BSP_PIN_I2S_MCLK    8    // [OK] 放音实机出声，整条链路验证通过
#define BSP_PIN_I2S_BCLK    9    // [OK]
#define BSP_PIN_I2S_LRCK    10   // [OK] 官方名 I2S_LRC
#define BSP_PIN_I2S_DOUT    12   // [OK] ESP32 → 编解码器（放音）
#define BSP_PIN_I2S_DIN     11   // [OK] 编解码器 → ESP32（录音），电平表实测有响应
#define BSP_PIN_PA_CTRL     7    // [OK] 功放使能，高电平开

// 放音/录音：同一 I2S 端口全双工、MIC1+MIC2 标准 I2S
#define BSP_I2S_RATE        16000 // [OK] 官方放音/录音均用 16kHz，实机出声验证
#define BSP_I2S_MCLK_MULT   256 // [OK] MCLK = 256 × fs，实机出声验证

// ============================================================================
// Micro SD — 注意是 SD_MMC 4-bit (SDIO)，不是 SPI！
// ============================================================================
#define BSP_PIN_SD_CLK      16   // [OK] commit 20fd930 + 实测 SDHC 32GB 挂载成功
#define BSP_PIN_SD_CMD      15   // [OK]
#define BSP_PIN_SD_D0       17   // [OK]
#define BSP_PIN_SD_D1       18   // [OK]
#define BSP_PIN_SD_D2       13   // [OK]
#define BSP_PIN_SD_D3       14   // [OK]

// ============================================================================
// WS2812B RGB 灯
// ============================================================================
#define BSP_PIN_RGB_LED     48   // [OK] 跑灯实测正常
#define BSP_RGB_LED_COUNT   8    // [OK] 逐颗点亮实测确认为 8 颗
