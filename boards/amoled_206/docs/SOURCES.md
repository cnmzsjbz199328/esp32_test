# ESP32-S3-Touch-AMOLED-2.06 资料来源档案

> 本档案只记录**实际拿到并读过**的资料。未获取的一律进第 2 节，不得出现在第 1、3、4 节。
> 第 3 节的「来源」必须与 `bsp_pins.h` 行内标记文字一致 —— `tools/check_status_sync.py` 会交叉比对。

## 1. 已获取的资料

| # | 类型 | 名称/URL | 获取日期 | 本地路径 | 是否读完 |
|---|---|---|---|---|---|
| 1 | 原理图 | ESP32-S3-Touch-AMOLED-2.06-Schematic-V1.0.pdf，https://raw.githubusercontent.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.06/main/Schematic/ESP32-S3-Touch-AMOLED-2.06-Schematic-V1.0.pdf | 2026-08-06 | boards/amoled_206/docs/refs/ESP32-S3-Touch-AMOLED-2.06-Schematic-V1.0.pdf | 是（单页，ESP32-S3 / AMOLED / Touch / PMIC / Audio / IMU / RTC / SD 完整通读） |
| 2 | Wiki 主页 | https://www.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-2.06 | 2026-08-06 | — | 是（Peripheral Quick Reference 与 Pinout Definition 表格通读） |
| 3 | Wiki 子页 | https://www.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-2.06_Resources | 2026-08-06 | — | 是（Resources 页面直链汇总） |
| 4 | Wiki 子页 | https://www.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-2.06_Using_Factory_Firmware | 2026-08-06 | — | 是 |
| 5 | Wiki 子页 | https://www.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-2.06_Working_with_Arduino | 2026-08-06 | — | 是 |
| 6 | Wiki 子页 | https://www.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-2.06_Working_with_ESP-IDF | 2026-08-06 | — | 是 |
| 7 | Wiki 子页 | https://www.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-2.06_XiaoZhi_AI_Application_Tutorial | 2026-08-06 | — | 是（232KB 打印件，比对确认缺图） |
| 8 | Wiki 子页 | https://www.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-2.06_XiaoZhi_AI_Application_Tutorial | 2026-08-06 | — | 是（1.93MB 打印件，比对确认含完整流程图） |
| 9 | 官方示例 | pin_config.h（摘自官方 Demo repo examples/arduino/libraries/Mylibrary/pin_config.h） | 2026-08-06 | boards/amoled_206/docs/refs/demo/pin_config.h | 是（硬件引脚定义与芯片型号选择宏） |
| 10 | Datasheet | CO5300 Datasheet V0.00，https://files.waveshare.com/wiki/common/CO5300_Datasheet_V0.00.pdf | 2026-08-06 | archive/amoled_206/CO5300_Datasheet_V0.00.pdf | 部分（226 页；§6.4 AC Timings 读完，寄存器章节未通读） |
| 11 | Datasheet | FT3168 Datasheet，https://files.waveshare.com/wiki/common/FT3168.pdf | 2026-08-06 | archive/amoled_206/FT3168.pdf | 是（17 页，I2C 接口规格与引脚定义读完） |
| 12 | Datasheet | AXP2101 (X-Powers) 充电规格，https://files.waveshare.com/wiki/common/X-power-AXP2101_SWcharge_V1.0.pdf | 2026-08-06 | archive/amoled_206/X-power-AXP2101_SWcharge_V1.0.pdf | 否（已入仓，本轮未判读） |
| 13 | 官方示例 | axp2101_demo_init.cpp（摘自官方 Demo repo 05_LVGL_AXP2101_ADC_Data） | 2026-08-11 | boards/amoled_206/docs/refs/demo/axp2101_demo_init.cpp | 是（AXP2101 0x34 初始化与 5 通道 ADC 测量使能序列，官方代码对 ALDO/BLDO 保持默认未改动电压） |
| 14 | 官方示例 | Arduino_FT3x68 touch notes（摘自官方 Demo repo Arduino_DriveBus 与 Arduino LVGL 示例） | 2026-08-11 | boards/amoled_206/docs/refs/demo/ft3x68_touch_notes.md | 是（FT3168 地址、DeviceID、坐标寄存器、power mode 与复位时序） |
| 15 | Datasheet | QMI8658C Datasheet，https://files.waveshare.com/wiki/common/QMI8658C.pdf | 2026-08-11 | archive/amoled_206/QMI8658C.pdf | 是（WHO_AM_I、CTRL1/2/3/7、输出寄存器与 ±8g/±512dps 换算） |
| 16 | Datasheet + 官方示例 | PCF85063 Datasheet，https://files.waveshare.com/wiki/common/Pcf85063atl1118-NdPQpTGE-loeW7GbZ7.pdf；官方 SensorLib `PCF85063Constants.h` | 2026-08-11 | archive/amoled_206/Pcf85063atl1118-NdPQpTGE-loeW7GbZ7.pdf | 是（RTC I2C 地址、RAM byte、秒/分/时/日/月/年 BCD 寄存器与 OS 位） |
| 17 | 官方示例 | SD_MMC notes（摘自官方 Demo repo 07_LVGL_SD_Test） | 2026-08-11 | boards/amoled_206/docs/refs/demo/sd_mmc_notes.md | 是（`SD_MMC.setPins(CLK,CMD,D0)` 与 `begin("/sdcard", true)`，确认 1-bit SDMMC 挂载路径） |
| 18 | Datasheet + 官方示例 | ES8311 Datasheet，https://files.waveshare.com/wiki/common/ES8311.DS.pdf；ES8311 audio notes（摘自官方 Demo repo 08_ES8311） | 2026-08-11 | archive/amoled_206/ES8311.DS.pdf | 是（ES8311 地址、0xFD/0xFE chip-id、16kHz/16-bit I2S 初始化路径） |
| 19 | Datasheet | ES7210 Datasheet，https://files.waveshare.com/wiki/common/ES7210-datasheet.pdf | 2026-08-11 | archive/amoled_206/ES7210-datasheet.pdf | 部分（11 页产品简介；无 chip-id 寄存器表，ES7210 身份仍靠官方资源点名与 0x40 在线） |
| 20 | 官方示例 | GravitySphere / Immersive block：`waveshareteam/ESP32-S3-Touch-AMOLED-2.06` `examples/esp-idf/04_Immersive_block/main/main.c` | 2026-08-11 | boards/amoled_206/docs/refs/demo/gravitysphere_notes.md | 是（确认官方重力小球/形状使用 ESP-IDF BSP + LVGL：`bsp_display_start()` 初始化显示，形状为 `lv_obj_t`，运动时在 `bsp_display_lock()` 内 `lv_obj_set_pos()`，脏区与 flush 交给 LVGL/BSP 管线） |

> 原原理图 PDF 入库在 [docs/refs/ESP32-S3-Touch-AMOLED-2.06-Schematic-V1.0.pdf](refs/ESP32-S3-Touch-AMOLED-2.06-Schematic-V1.0.pdf)。
> Wiki PDF 与 datasheet 原件存放在 `archive/amoled_206/`，清单为 [refs/archive.json](refs/archive.json)。
> 校验跑 `python tools/harvest_pdf.py --verify amoled_206`。

## 2. 未能获取的资料

| 类型 | 找过哪些地方 | 影响 |
|---|---|---|
| 官方示例 Demo 完整源码仓 | 2026-08-11 已成功抓取 GitHub `waveshareteam/ESP32-S3-Touch-AMOLED-2.06` 仓库 main 分支，并提取 AXP2101 初始化序列、FT3168/Arduino_FT3x68 触摸寄存器摘要，以及 `04_Immersive_block` GravitySphere/LVGL 对象移动实现 | 已获取一手 AXP2101 上电/ADC 序列、FT3168 Arduino 坐标读取路径，以及官方重力小球使用 LVGL/BSP 刷新管线的证据 |
| CO5300 **寄存器初始化序列** | 手册已取（§1 #10，226 页），本轮只判读 §6.4 AC Timings | **QSPI 时序上限已解决**（见 §4）。初始化寄存器序列仍依赖 Arduino_CO5300 驱动，未与手册寄存器章节逐条对过 |
| FT3168 **寄存器映射** | 手册已取（§1 #11），通读完毕；官方 Arduino_FT3x68 源码摘要已入库（§1 #14） | 手册给出 I2C 接口规格（≤400 kbps）与引脚定义，但**通篇未印出从机地址**，也没有寄存器表；0x38 与坐标寄存器来自官方 Arduino 示例源码 |
| AXP2101 PMIC 判读 | 手册已入仓（§1 #12），本轮未读 | **电池分压系数仍未知。** 本板是 PMIC 电源管理，电量经 AXP2101 读取而非 GPIO 分压，**不要照抄 lcd_085 的 ×3.0** |
| PCB 板载丝印实物照片 | 无实物 | 外壳与 PCB 丝印标记无法实物核对 |
| 实物 | 2026-08-11 已接入 COM13 / MAC 28:84:85:90:bf:ac，并完成 Touch/TpInt 人工观察 | Touch 坐标跟手、方向正常、TP_INT 触摸低电平/状态变化已确认；圆角遮挡导致 UI 需安全区缩进 |

## 3. 关键参数来源对照

`[REF]` 在本板指「官方原理图 或 官方示例代码」。`[OK]` 必须同时有实机日志和肉眼/测量判据。

| 参数 | 值 | 来源 | 位置 |
|---|---|---|---|
| BSP_PIN_AMOLED_CS | 12 | 原理图+示例 | 实机驱动通过 (CO5300 QSPI CS) |
| BSP_PIN_AMOLED_SCK | 11 | 原理图+示例 | 实机驱动通过 (CO5300 QSPI SCK) |
| BSP_PIN_AMOLED_D0 | 4 | 原理图+示例 | 实机驱动通过 (CO5300 QSPI SIO0) |
| BSP_PIN_AMOLED_D1 | 5 | 原理图+示例 | 实机驱动通过 (CO5300 QSPI SIO1) |
| BSP_PIN_AMOLED_D2 | 6 | 原理图+示例 | 实机驱动通过 (CO5300 QSPI SIO2) |
| BSP_PIN_AMOLED_D3 | 7 | 原理图+示例 | 实机驱动通过 (CO5300 QSPI SIO3) |
| BSP_PIN_AMOLED_RST | 8 | 原理图+示例 | 实机驱动通过 (CO5300 QSPI RESET) |
| BSP_PIN_AMOLED_TE | 13 | 原理图 | 原理图 LCD_TE |
| BSP_AMOLED_QSPI_FREQ_MAX | 50000000 | Datasheet | CO5300 Datasheet V0.00 §6.4 TSCYC Write MIN 20ns + Note 3 |
| BSP_AMOLED_QSPI_READ_FREQ_MAX | 10000000 | Datasheet | CO5300 Datasheet V0.00 §6.4 TSCYC Read MIN 100ns |
| BSP_PIN_TOUCH_SDA | 15 | 原理图+示例+实机 | 实机 FT3168 0x38 通讯与坐标读取通过 (SDA15) |
| BSP_PIN_TOUCH_SCL | 14 | 原理图+示例+实机 | 实机 FT3168 0x38 通讯与坐标读取通过 (SCL14) |
| BSP_PIN_TOUCH_INT | 38 | 原理图+示例+实机 | 实机触摸时 TP_INT 出现低电平/状态变化 |
| BSP_PIN_TOUCH_RST | 9 | 原理图+示例+实机 | 实机 FT3168 reset 后 DeviceID=0x03 且 raw 坐标读取通过 |
| BSP_TOUCH_I2C_ADDR | 0x38 | 官方示例+实机 | 实机 I2C 扫描与 FT3168 初始化通过 (0x38) |
| BSP_FT3168_DEVICE_ID | 0x03 | 官方示例+实机 | 实机读取 FT3168 DeviceID@0xA0 = 0x03 |
| BSP_TOUCH_I2C_FREQ_MAX | 400000 | Datasheet | FT3168 Datasheet: "Serial interfaces: I2C slave, up to 400Kbps" |
| BSP_PIN_I2C_SDA | 15 | 原理图 | 实机 I2C 扫描通过 (0x18/0x34/0x38/0x40/0x51/0x6B) |
| BSP_PIN_I2C_SCL | 14 | 原理图 | 实机 I2C 扫描通过 (0x18/0x34/0x38/0x40/0x51/0x6B) |
| BSP_I2C_FREQ | 400000 | Datasheet | FT3168 Datasheet: "Serial interfaces: I2C slave, up to 400Kbps" |
| BSP_PIN_SD_CMD | 1 | 原理图+示例+实机 | 实机 SD_MMC 1-bit SDHC 29818MB rwOK (CMD1) |
| BSP_PIN_SD_CLK | 2 | 原理图+示例+实机 | 实机 SD_MMC 1-bit SDHC 29818MB rwOK (CLK2) |
| BSP_PIN_SD_D0 | 3 | 原理图+示例+实机 | 实机 SD_MMC 1-bit SDHC 29818MB rwOK (D0) |
| BSP_PIN_SD_CS | 17 | 原理图+示例 | 原理图 SD_CS / 示例 SDMMC_CS=17，官方 SD_MMC 挂载路径未使用 |
| BSP_PIN_IMU_INT1 | 21 | 原理图 | 原理图 QMI_INT1 |
| BSP_PIN_RTC_INT | 39 | 原理图 | 原理图 RTC_INT |
| BSP_PCF85063_ADDR | 0x51 | 官方 SensorLib | 官方 SensorLib PCF85063_SLAVE_ADDRESS |
| BSP_PCF85063_RAM_REG | 0x03 | 官方 SensorLib | 官方 SensorLib PCF85063_RAM_REG |
| BSP_PCF85063_SEC_REG | 0x04 | 官方 SensorLib | 官方 SensorLib PCF85063_SEC_REG |
| BSP_QMI8658_ADDR | 0x6B | 官方文档+实机 | 实机 I2C 扫描与 QMI8658 WHOAMI/raw 读取通过 (0x6B) |
| BSP_QMI8658_CHIP_ID | 0x05 | Datasheet+实机 | 实机 WHO_AM_I@0x00=0x05, 匹配 QMI8658C Datasheet Table 23 |
| BSP_QMI8658_ACC_LSB_PER_G | 4096 | Datasheet+实机 | 实机静止 accel=1037mg, 匹配 QMI8658C Datasheet Table 7: +/-8g = 4096 LSB/g |
| BSP_QMI8658_GYR_LSB_PER_DPS | 64 | Datasheet | QMI8658C Datasheet CTRL3 +/-512dps = 64 LSB/dps |
| BSP_PIN_I2S_MCLK | 16 | 原理图+实机 | 实机听到 1kHz 与启动三音阶，放音链路整体验证 |
| BSP_PIN_I2S_SCLK | 41 | 原理图+实机 | 实机听到 1kHz 与启动三音阶，放音链路整体验证 |
| BSP_PIN_I2S_LRCK | 45 | 原理图+实机 | 实机听到 1kHz 与启动三音阶，放音链路整体验证 |
| BSP_PIN_I2S_DSDIN | 40 | 原理图+实机 | 实机听到 1kHz 与启动三音阶，放音数据线成立 |
| BSP_PIN_I2S_ASDOUT | 42 | 原理图+实机 | 实机说话/轻敲时 MIC peak 明显变化，录音数据线成立 |
| BSP_PIN_PA_CTRL | 46 | 原理图+实机 | 实机听到声音，NS4150B 功放使能成立 |
| BSP_ES8311_ADDR | 0x18 | 官方文档+实机 | 实机 ES8311 @0x18 初始化成功且 chip-id=0x8311 |
| BSP_ES8311_CHIP_ID1 | 0x83 | Datasheet+实机 | 实机 ES8311 REGISTER 0XFD=0x83, 匹配 datasheet default |
| BSP_ES8311_CHIP_ID2 | 0x11 | Datasheet+实机 | 实机 ES8311 REGISTER 0XFE=0x11, 匹配 datasheet default |
| BSP_ES7210_ADDR | 0x40 | 官方文档+实机 | 实机 ES7210 @0x40 初始化成功，且 peak 随说话/轻敲变化（peak 非 0 本身不构成判据） |
| BSP_I2S_RATE | 16000 | 官方示例 | 官方 ES8311 示例 EXAMPLE_SAMPLE_RATE=16000 |
| BSP_I2S_MCLK_MULT | 256 | Datasheet+驱动 | ES8311/ES7210 共用 MCLK = 256 * sample_rate |
| BSP_PIN_USB_N | 19 | 原理图 | 原理图 USB_N |
| BSP_PIN_USB_P | 20 | 原理图 | 原理图 USB_P |
| BSP_PIN_UART_TX | 43 | 原理图 | 原理图 U0TXD |
| BSP_PIN_UART_RX | 44 | 原理图 | 原理图 U0RXD |
| BSP_PIN_BTN_BOOT | 0 | 原理图 | 原理图 Key1 / BOOT |
| BSP_PIN_SYS_OUT | 10 | 原理图 | 原理图 SYS_OUT (PWR key / PMIC IRQ/STATUS 关联) |

## 4. 存疑与冲突

### 4.1 v0.1.0 6 个 AMOLED 引脚宏的撤回与修正（详见 CHANGELOG v0.2.0）

v0.1.0 的 `bsp_pins.h` 中，AMOLED 引脚被错记为 CS=9, SCK=10, D0=11, D1=12, D2=13, D3=14（标注 `[DOC] Wiki section Hardware`）。
经过原理图与官方示例代码 `boards/amoled_206/docs/refs/demo/pin_config.h` 的双重核对，实际对应关系为：
- CS = 12 (原 9 实际是 TP_RESET)
- SCK = 11 (原 10 实际是 SYS_OUT)
- D0 = 4 (原 11 实际是 SCK)
- D1 = 5 (原 12 实际是 CS)
- D2 = 6 (原 13 实际是 TE)
- D3 = 7 (原 14 实际是 SCL)

此为典型推断错（误将 GPIO 连续编号假设为 QSPI 信号线）。已在 v0.2.0 中彻底修正。

### 4.2 优先取证四项结论

1. **QSPI 时钟频率未知 (已知缺口)**：官方示例使用 `Arduino_ESP32QSPI`，在 Demo 代码中未显示传入自定义 clock_speed 参数，采用默认配置。无硬件时序标定前，暂不定义 `BSP_AMOLED_QSPI_FREQ`。
2. **AMOLED 驱动 IC 型号与初始化寄存器序列**：驱动 IC 为 **CO5300**（QSPI 总线，分辨率 410x502）。初始化关键寄存器为：`0x11` (SLPOUT), `0xFE` (0x00 Page Select), `0xC4` (0x80 SPI Mode Ctrl), `0x3A` (0x55 16-bit RGB565 format), `0x53` (0x20 CTRL Display1), `0x63` (0xFF Brightness HBM), `0x29` (DISPON), `0x51` (0xD0 Normal Brightness), `0x58` (0x00 CE off)。
3. **触摸控制器型号**：触摸控制器为 **FT3168**（I2C 地址 0x38），引脚为 SDA=15, SCL=14, INT=38, RST=9。
   v0.6.0 起 `bsp_caps.h` 的 `BSP_HAS_TOUCH` 重新置 1：这次不是“有外设就声明能力”，
   而是 `touch.cpp/.h` 已提供 `bsp_touch_init/ready/read/raw/monitor`。2026-08-11 实机日志确认 `DeviceID@0xA0=0x03`，
   触摸 `[tp] DOWN/UP` 坐标随手指变化；肉眼确认左小右大、上小下大、跟手正常，TP_INT 触摸时出现低电平/状态变化。
4. **PMIC 型号与电池分压**：电源管理芯片为 **AXP2101**（I2C 地址 0x34），
   内置 14-bit ADC，可测量 VBUS / VBAT / SYS_V / TS 四路。
   **本板不存在外部 GPIO 电池分压电阻网络**，绝对不定义或套用 0.85 板的 `×3.0` 外部分压系数！

### 4.3 wiki-06 与 wiki-07 打印对比

- `wiki-06-xiaozhi-ai-application-tutorial.pdf` (232 KB)：文本完整，但 HTML 打印时丢失了所有 Markdown/HTML 图片。
- `wiki-07-xiaozhi-ai-application-tutorial.pdf` (1.93 MB)：完整包含全部流程图与软件配置截图。
- 判读结论：两份教程均为 XiaoZhi AI 烧录及 ESP-IDF 配置流程，均未包含任何硬件 Pinout 表格或原理图信息。

### 4.4 QSPI 写时钟与读时钟差 5 倍（v0.4.0）

`CO5300 Datasheet V0.00` §6.4 AC Timings Characteristics：

| 参数 | 条件 | MIN | 换算 |
|---|---|---|---|
| TSCYC | Clock cycle (**Write**) | 20 ns | **50 MHz** |
| TSCYC | Clock cycle (**Read**) | 100 ns | **10 MHz** |

同节 Note 3 独立复述了写侧上限：
> "The max SCL sequence of 4-wire QSPI transferring RGB888, RGB666 and RGB555 is 50Mhz."

**这是本板 v0.1.0 起挂了三版的头号缺口**（原话：「QSPI 时钟频率 —— 跑超会花屏，
且没有编译期信号」），现在有了一手手册来源。

两条都要记，因为**它们的失败症状完全不同**：

- 写超过 50 MHz → 花屏。没有任何编译期或运行期信号；
- 用写侧的 50 MHz 去**读**寄存器 → 读回垃圾值。这一条更阴 ——
  症状看起来像「芯片没响应」，人会去查引脚、查上电时序、查 I2C 地址，
  而实际只是读时钟超了 10 倍。

写侧同时有两个独立表述（时序表 + Note 3）互相印证；读侧只有时序表一处。
按 SOURCE_HARVESTING §1，**互证不升级为 `[OK]`**，两条都是 `[REF]`。

### 4.5 FT3168 手册背书的是速率，不是地址（v0.4.0）

FT3168 手册（17 页）已通读，能确认的是：
- "Serial interfaces: I2C slave, up to 400Kbps" → `BSP_TOUCH_I2C_FREQ_MAX`；
- 引脚定义（SCL pin 20 / SDA pin 21）与 INT/RST 上电要求。

**但手册通篇没有印出从机地址**，只给了 A[6:0] 的传输格式图。
所以 `0x38` 至今仍**只有官方示例一个来源** —— 拿到了手册不等于手册回答了你的问题。
把「已取手册」和「地址已有一手来源」混为一谈，就是又一次
「取证到了不等于有支持」（SOURCE_HARVESTING §4.7）的变体。

## 5. 本板与其它板的结构性差异

- **自发光 AMOLED，无背光控制**：AMOLED 像素自带发光，背光控制宏 `BSP_HAS_BACKLIGHT=0`。亮度调节通过 CO5300 寄存器 `0x51` (WDBRIGHTNESSVALNOR) 发送 I8/SPI 指令实现，而非 GPIO PWM。
- **PMIC (AXP2101) 电源架构**：完全取代简单的 GPIO 锁存与外部电阻分压电路。系统电源（SYS_OUT）、RTC/IMU/Touch 供电及电池充放电均由 AXP2101 芯片内部 Reg/ADC 统一管理。
- **QSPI 高速显示总线**：不同于 0.85 (SPI+GC9107) 与 1.54 (SPI+ST7789V2)，本板使用 4-bit QSPI 高速总线 (D0-D3) 驱动 410x502 高清屏。
