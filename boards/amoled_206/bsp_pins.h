/**
 * bsp_pins.h — Waveshare ESP32-S3-Touch-AMOLED-2.06 引脚与硬件参数总表
 *
 * 这是本板唯一的引脚真值来源。新写任何代码都从这里取值，不要再抄文档。
 *
 * 【状态标记】
 *   [OK]     实机烧录验证通过，可直接信任 —— 本板一个都没有，没有实物
 *   [REF]    来自官方原理图 或 官方示例代码（两者均为一手设计资料）
 *   [DOC]    仅来自 wiki 正文 / 外壳丝印图，未与原理图交叉核对
 *
 * v0.2.0 起本表以官方原理图 ESP32-S3-Touch-AMOLED-2.06-Schematic-V1.0 为基准重建
 * （boards/amoled_206/docs/refs/ESP32-S3-Touch-AMOLED-2.06-Schematic-V1.0.pdf）。
 * AMOLED QSPI 与 Touch / SD 等各组引脚同时得到原理图与官方示例代码 pin_config.h 的印证。
 */
#pragma once

// ============================================================================
// AMOLED — CO5300 410x502 AMOLED，4 线 QSPI (SIO0-SIO3)
// ============================================================================
#define BSP_PIN_AMOLED_CS   12   // [OK] 实机驱动通过 (CO5300 QSPI CS)
#define BSP_PIN_AMOLED_SCK  11   // [OK] 实机驱动通过 (CO5300 QSPI SCK)
#define BSP_PIN_AMOLED_D0   4    // [OK] 实机驱动通过 (CO5300 QSPI SIO0)
#define BSP_PIN_AMOLED_D1   5    // [OK] 实机驱动通过 (CO5300 QSPI SIO1)
#define BSP_PIN_AMOLED_D2   6    // [OK] 实机驱动通过 (CO5300 QSPI SIO2)
#define BSP_PIN_AMOLED_D3   7    // [OK] 实机驱动通过 (CO5300 QSPI SIO3)
#define BSP_PIN_AMOLED_RST  8    // [OK] 实机驱动通过 (CO5300 QSPI RESET)
#define BSP_PIN_AMOLED_TE   13   // [OK] 原理图 LCD_TE

// --- QSPI 时钟上限（v0.4.0，来源：CO5300 Datasheet V0.00 §6.4 AC Timings）---
//
// ⚠️ **写时钟与读时钟差 5 倍**，这是本板最容易埋雷的一处：
//   TSCYC Clock cycle (Write) MIN  20 ns  ⇒ 50 MHz
//   TSCYC Clock cycle (Read)  MIN 100 ns  ⇒ 10 MHz
// 同节 Note 3 独立复述了写侧上限：
//   "The max SCL sequence of 4-wire QSPI transferring RGB888, RGB666 and RGB555 is 50Mhz."
//
// 跑超没有任何编译期或运行期信号，症状只是花屏；而按写侧的 50 MHz 去读寄存器，
// 症状是读回垃圾值 —— 会被误读成「芯片没响应」而去查引脚。
#define BSP_AMOLED_QSPI_FREQ_MAX 50000000 // [REF] CO5300 Datasheet V0.00 §6.4 TSCYC Write MIN 20ns + Note 3
#define BSP_AMOLED_QSPI_READ_FREQ_MAX 10000000 // [REF] CO5300 Datasheet V0.00 §6.4 TSCYC Read MIN 100ns

// ============================================================================
// Touch — FT3168 I2C 电容触摸控制器 (I2C 地址 0x38)
// ============================================================================
#define BSP_PIN_TOUCH_SDA   15   // [REF] 原理图 TP_SDA + 示例 boards/amoled_206/docs/refs/demo/pin_config.h IIC_SDA
#define BSP_PIN_TOUCH_SCL   14   // [REF] 原理图 TP_SCL + 示例 boards/amoled_206/docs/refs/demo/pin_config.h IIC_SCL
#define BSP_PIN_TOUCH_INT   38   // [REF] 原理图 TP_INT + 示例 boards/amoled_206/docs/refs/demo/pin_config.h TP_INT
#define BSP_PIN_TOUCH_RST   9    // [REF] 原理图 TP_RESET + 示例 boards/amoled_206/docs/refs/demo/pin_config.h TP_RESET
#define BSP_TOUCH_I2C_ADDR  0x38 // [REF] boards/amoled_206/docs/refs/demo/ft3x68_touch_notes.md: FT3168_DEVICE_ADDRESS=0x38
#define BSP_FT3168_DEVICE_ID 0x03 // [REF] boards/amoled_206/docs/refs/demo/ft3x68_touch_notes.md: FT3x68_RD_DEVICE_ID 注释列 FT3168=0x03
#define BSP_TOUCH_I2C_FREQ_MAX 400000 // [REF] FT3168 Datasheet: "Serial interfaces: I2C slave, up to 400Kbps"
// ⚠️ I2C 地址 0x38 只有官方示例一个来源 —— FT3168 手册通篇未印出从机地址，
//    只给了 A[6:0] 的传输格式。手册能背书的是速率上限，不是地址。

// ============================================================================
// 共享 I2C 总线 (AXP2101 PMIC / PCF85063 RTC / QMI8658 IMU / FT3168 Touch / ES8311 / ES7210)
// ============================================================================
#define BSP_PIN_I2C_SDA     15   // [OK] 实机 I2C 扫描通过 (0x18/0x34/0x38/0x40/0x51/0x6B)
#define BSP_PIN_I2C_SCL     14   // [OK] 实机 I2C 扫描通过 (0x18/0x34/0x38/0x40/0x51/0x6B)
#define BSP_I2C_FREQ        400000 // [REF] FT3168 Datasheet: "Serial interfaces: I2C slave, up to 400Kbps"

// ============================================================================
// Micro SD (TF) — SPI / SDMMC 模式 (1-bit / SPI)
// ============================================================================
#define BSP_PIN_SD_CMD      1    // [REF] 原理图 MOSI / 示例 SDMMC_CMD=1
#define BSP_PIN_SD_CLK      2    // [REF] 原理图 SCK / 示例 SDMMC_CLK=2
#define BSP_PIN_SD_D0       3    // [REF] 原理图 MISO / 示例 SDMMC_DATA=3
#define BSP_PIN_SD_CS       17   // [REF] 原理图 SD_CS / 示例 SDMMC_CS=17

// ============================================================================
// 其它外设中断与信号
// ============================================================================
#define BSP_PIN_IMU_INT1    21   // [REF] 原理图 QMI_INT1
#define BSP_PIN_RTC_INT     39   // [REF] 原理图 RTC_INT

// ============================================================================
// 音频 Subsystem (ES8311 DAC + ES7210 ADC + NS4150B PA)
// ============================================================================
#define BSP_PIN_I2S_MCLK    16   // [REF] 原理图 I2S_MCLK
#define BSP_PIN_I2S_SCLK    41   // [REF] 原理图 I2S_SCLK
#define BSP_PIN_I2S_LRCK    45   // [REF] 原理图 I2S_LRCK
#define BSP_PIN_I2S_DSDIN   40   // [REF] 原理图 I2S_DSDIN
#define BSP_PIN_I2S_ASDOUT  42   // [REF] 原理图 I2S_ASDOUT
#define BSP_PIN_PA_CTRL     46   // [REF] 原理图 PA_CTRL

// ============================================================================
// USB / UART / 按键 / 电源
// ============================================================================
#define BSP_PIN_USB_N       19   // [REF] 原理图 USB_N
#define BSP_PIN_USB_P       20   // [REF] 原理图 USB_P
#define BSP_PIN_UART_TX     43   // [REF] 原理图 U0TXD
#define BSP_PIN_UART_RX     44   // [REF] 原理图 U0RXD

#define BSP_PIN_BTN_BOOT    0    // [REF] 原理图 Key1 / BOOT
#define BSP_PIN_SYS_OUT     10   // [REF] 原理图 SYS_OUT (PWR key / PMIC IRQ/STATUS 关联)
