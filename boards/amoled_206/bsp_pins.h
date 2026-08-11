/**
 * bsp_pins.h — Waveshare ESP32-S3-Touch-AMOLED-2.06 引脚与硬件参数总表
 *
 * 这是本板唯一的引脚真值来源。新写任何代码都从这里取值，不要再抄文档。
 *
 * 【状态标记】
 *   [OK]     实机烧录验证通过，可直接信任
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
#define BSP_PIN_TOUCH_SDA   15   // [OK] 实机 FT3168 0x38 通讯与坐标读取通过 (SDA15)
#define BSP_PIN_TOUCH_SCL   14   // [OK] 实机 FT3168 0x38 通讯与坐标读取通过 (SCL14)
#define BSP_PIN_TOUCH_INT   38   // [OK] 实机触摸时 TP_INT 出现低电平/状态变化
#define BSP_PIN_TOUCH_RST   9    // [OK] 实机 FT3168 reset 后 DeviceID=0x03 且 raw 坐标读取通过
#define BSP_TOUCH_I2C_ADDR  0x38 // [OK] 实机 I2C 扫描与 FT3168 初始化通过 (0x38)
#define BSP_FT3168_DEVICE_ID 0x03 // [OK] 实机读取 FT3168 DeviceID@0xA0 = 0x03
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
#define BSP_PIN_SD_CMD      1    // [OK] 实机 SD_MMC 1-bit SDHC 29818MB rwOK (CMD1)
#define BSP_PIN_SD_CLK      2    // [OK] 实机 SD_MMC 1-bit SDHC 29818MB rwOK (CLK2)
#define BSP_PIN_SD_D0       3    // [OK] 实机 SD_MMC 1-bit SDHC 29818MB rwOK (D0)
#define BSP_PIN_SD_CS       17   // [REF] 原理图 SD_CS / 示例 SDMMC_CS=17，官方 SD_MMC 挂载路径未使用

// ============================================================================
// 其它外设中断与信号
// ============================================================================
#define BSP_PIN_IMU_INT1    21   // [REF] 原理图 QMI_INT1
#define BSP_PIN_RTC_INT     39   // [REF] 原理图 RTC_INT
#define BSP_PCF85063_ADDR   0x51 // [REF] 官方 SensorLib PCF85063_SLAVE_ADDRESS
#define BSP_PCF85063_RAM_REG 0x03 // [REF] 官方 SensorLib PCF85063_RAM_REG
#define BSP_PCF85063_SEC_REG 0x04 // [REF] 官方 SensorLib PCF85063_SEC_REG
#define BSP_QMI8658_ADDR    0x6B // [OK] 实机 I2C 扫描与 QMI8658 WHOAMI/raw 读取通过 (0x6B)
#define BSP_QMI8658_CHIP_ID 0x05 // [OK] 实机 WHO_AM_I@0x00=0x05, 匹配 QMI8658C Datasheet Table 23
#define BSP_QMI8658_ACC_LSB_PER_G 4096 // [OK] 实机静止 accel=1037mg, 匹配 QMI8658C Datasheet Table 7: +/-8g = 4096 LSB/g
#define BSP_QMI8658_GYR_LSB_PER_DPS 64 // [REF] QMI8658C Datasheet CTRL3 +/-512dps = 64 LSB/dps

// ============================================================================
// 音频 Subsystem (ES8311 DAC + ES7210 ADC + NS4150B PA)
// ============================================================================
// v0.14.0：这一组从 [REF] 升 [OK]，判据是**耳朵和眼睛**，不是自检的返回值。
//   放音侧（MCLK/SCLK/LRCK/DSDIN/PA_CTRL 五根）：开机听到 523/659/784Hz 三音短音阶。
//     I2C 上的 chip-id 只证明 0x18 是 ES8311；六根 I2S 线接没接对，
//     只有喇叭出声能证明 —— 这正是 touch_lcd_154 走过的同一条判据。
//   录音侧（ASDOUT 一根）：对麦克风说话/轻敲表体时，屏幕底部 MIC peak 明显变化。
//     ⚠️ peak **非 0 不算数**（底噪与串扰同样非 0），随声音起伏才算。
// 仍未证明、不要顺手写进文档的：录音回放保真度（没做写卡回放）、
// MIC1/MIC2 分路（bsp_mic_read() 只取立体声帧的左声道）、音量线性度、功放失真。
#define BSP_PIN_I2S_MCLK    16   // [OK] 实机听到 1kHz 与启动三音阶，放音链路整体验证
#define BSP_PIN_I2S_SCLK    41   // [OK] 实机听到 1kHz 与启动三音阶，放音链路整体验证
#define BSP_PIN_I2S_LRCK    45   // [OK] 实机听到 1kHz 与启动三音阶，放音链路整体验证
#define BSP_PIN_I2S_DSDIN   40   // [OK] 实机听到 1kHz 与启动三音阶，放音数据线成立
#define BSP_PIN_I2S_ASDOUT  42   // [OK] 实机说话/轻敲时 MIC peak 明显变化，录音数据线成立
#define BSP_PIN_PA_CTRL     46   // [OK] 实机听到声音，NS4150B 功放使能成立
#define BSP_ES8311_ADDR     0x18 // [OK] 实机 ES8311 @0x18 初始化成功且 chip-id=0x8311
#define BSP_ES8311_CHIP_ID1 0x83 // [OK] 实机 ES8311 REGISTER 0XFD=0x83, 匹配 datasheet default
#define BSP_ES8311_CHIP_ID2 0x11 // [OK] 实机 ES8311 REGISTER 0XFE=0x11, 匹配 datasheet default
#define BSP_ES7210_ADDR     0x40 // [OK] 实机 ES7210 @0x40 初始化成功，且 peak 随说话/轻敲变化（peak 非 0 本身不构成判据）
#define BSP_I2S_RATE        16000 // [REF] 官方 ES8311 示例 EXAMPLE_SAMPLE_RATE=16000
#define BSP_I2S_MCLK_MULT   256 // [REF] ES8311/ES7210 共用 MCLK = 256 * sample_rate

// ============================================================================
// USB / UART / 按键 / 电源
// ============================================================================
#define BSP_PIN_USB_N       19   // [REF] 原理图 USB_N
#define BSP_PIN_USB_P       20   // [REF] 原理图 USB_P
#define BSP_PIN_UART_TX     43   // [REF] 原理图 U0TXD
#define BSP_PIN_UART_RX     44   // [REF] 原理图 U0RXD

#define BSP_PIN_BTN_BOOT    0    // [REF] 原理图 Key1 / BOOT
#define BSP_PIN_SYS_OUT     10   // [REF] 原理图 SYS_OUT (PWR key / PMIC IRQ/STATUS 关联)
