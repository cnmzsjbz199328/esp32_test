# ESP32-S3-ePaper-1.54 资料来源档案

> 本档案只记录**实际拿到并读过**的资料。未获取的一律进第 2 节，不得出现在第 1、3、4 节。
> 第 3 节的「来源」必须与 `bsp_pins.h` 行内标记文字一致 —— `tools/check_status_sync.py` 会交叉比对。

## 1. 已获取的资料

| # | 类型 | 名称/URL | 获取日期 | 本地路径 | 是否读完 |
|---|---|---|---|---|---|
| 1 | 原理图 | ESP32-S3-Touch-ePaper-1.54-Schematic.pdf，https://files.waveshare.com/wiki/ESP32-S3-ePaper-1.54/ESP32-S3-Touch-ePaper-1.54-Schematic.pdf | 2026-08-06 | boards/epaper_154/docs/refs/ESP32-S3-Touch-ePaper-1.54-Schematic.pdf | 是（单页，EPD/I2C/SD/音频/电源/IO映射表等全部读完） |
| 2 | Datasheet | 1.54inch_e-paper_V2_Datasheet.pdf，https://files.waveshare.com/wiki/common/1.54inch_e-paper_V2_Datasheet.pdf | 2026-08-06 | archive/epaper_154/1.54inch_e-paper_V2_Datasheet.pdf | 是（29页，时序、BUSY极性、RAM窗口寻址全读完） |
| 3 | Datasheet | PCF85063 Datasheet，https://files.waveshare.com/wiki/common/Pcf85063atl1118-NdPQpTGE-loeW7GbZ7.pdf | 2026-08-06 | archive/epaper_154/Pcf85063atl1118-NdPQpTGE-loeW7GbZ7.pdf | 是（65页，确认 I2C RTC 芯片规格） |
| 4 | Datasheet | SHTC3 Datasheet，https://files.waveshare.com/wiki/common/SHTC3_Datasheet.pdf | 2026-08-06 | archive/epaper_154/SHTC3_Datasheet.pdf | 是（13页，确认 I2C 温湿度传感器规格） |
| 5 | Wiki 主页 | https://docs.waveshare.com/ESP32-S3-ePaper-1.54 | 2026-08-06 | boards/epaper_154/docs/refs/wiki-text/wiki_01_main.txt | 是（主页正文 + 图示判读） |
| 6 | Wiki 主页 (打印2) | 同上 | 2026-08-06 | boards/epaper_154/docs/refs/wiki-text/wiki_02_main.txt | 是（比对确认为同一主页的不同打印，内容无差异） |
| 7 | Wiki 子页 | AI 应用教程 | 2026-08-06 | boards/epaper_154/docs/refs/wiki-text/wiki_03_ai_application_tutorial.txt | 是 |
| 8 | Wiki 子页 | FAQ 问答 | 2026-08-06 | boards/epaper_154/docs/refs/wiki-text/wiki_04_faq.txt | 是 |
| 9 | Wiki 子页 | Resources 资源区 | 2026-08-06 | boards/epaper_154/docs/refs/wiki-text/wiki_05_resources.txt | 是（一手原理图与 Datasheet 直链来源） |
| 10 | Wiki 子页 | Working with ESP-IDF | 2026-08-06 | boards/epaper_154/docs/refs/wiki-text/wiki_06_working_with_esp_idf.txt | 是 |
| 11 | Wiki 子页 | XiaoZhi AI 教程 | 2026-08-06 | boards/epaper_154/docs/refs/wiki-text/wiki_07_xiaozhi_ai_application_tutorial.txt | 是 |

> 七份 wiki PDF 原件与 Datasheet 存放于 `archive/epaper_154/`，
> 清单是被跟踪的 [refs/archive.json](refs/archive.json)。
> 校验跑 `python tools/harvest_pdf.py --verify epaper_154`。

## 2. 未能获取的资料

| 类型 | 找过哪些地方 | 影响 |
|---|---|---|
| 官方 Demo 代码（**存在，本轮未取**） | Resources 页第 3 节明确列有「ESP32-S3-ePaper-1.54 Demo (GitHub)」 | **不是没有，是没去取**。它不是 `*-Demo.zip` 而是 GitHub 仓库，本轮未克隆也未在线阅读。这是可信度阶梯第 3 层的板级代码，SD_CS 归属、触摸 IC 型号、LUT 波形三个已知缺口很可能都在里面。⚠️ 同批次的 amoled_206 正是靠在线读该仓库的 `pin_config.h` 完成互证的 —— 两块板对同类资料用了不同标准，**下一轮必须补取** |
| 触摸屏 controller 数据手册 | Wiki 页面及 Resources 区 | 具体触摸 IC 型号（I2C 地址及寄存器）未确定。故 `bsp_caps.h` 的 `BSP_HAS_TOUCH` 维持 `0` —— 引脚与外设存在，但型号未知且无 `bsp_touch_*` 实现（VERSIONING.md §2.1：能力宏 =1 要求「有此外设**且接口已实现**」） |
| 电池分压电阻准确阻值 | 原理图（已读完，见 §1 #1） | 原理图给出 BAT_ADC 经分压及 BAT_Control 开关，但未标注两个电阻的阻值，故**不定义** `BSP_BAT_ADC_RATIO` —— 从别的板抄一个过来就是制造假值（SOURCE_HARVESTING §4.5） |
| 实物 | 无 | 全表无一 `[OK]`，本板成熟度停在 draft |

## 3. 关键参数来源对照

| 参数 | 值 | 来源 | 位置 |
|---|---|---|---|
| BSP_PIN_EPD_BUSY | 8 | 原理图 | 原理图 IO8 (EPD_BUSY) |
| BSP_PIN_EPD_RST | 9 | 原理图 | 原理图 IO9 (EPD_RST) |
| BSP_PIN_EPD_DC | 10 | 原理图 | 原理图 IO10 (EPD_D/C) |
| BSP_PIN_EPD_CS | 11 | 原理图 | 原理图 IO11 (EPD_CS) |
| BSP_PIN_EPD_CLK | 12 | 原理图 | 原理图 IO12 (EPD_SCLK) |
| BSP_PIN_EPD_DIN | 13 | 原理图 | 原理图 IO13 (EPD_SDI) |
| BSP_PIN_EPD_PWR_EN | 6 | 原理图 | 原理图 IO6 (EPD3V3_EN) |
| BSP_EPD_BUSY_ACTIVE_HIGH | 1 | Datasheet | Datasheet Note 1.5-4: "When Busy is High ... data will not be issued" |
| BSP_EPD_PARTIAL_8PIXEL_ALIGN | 1 | Datasheet | Datasheet Set RAM X-address (0x44): A[5:0] unit is 1 byte (8 pixels) |
| BSP_EPD_W | 200 | Datasheet | Datasheet 1.54" 200(H)x200(V) |
| BSP_EPD_H | 200 | Datasheet | Datasheet 1.54" 200(H)x200(V) |
| BSP_PIN_I2C_SDA | 47 | 原理图 | 原理图 IO47 (SDA) |
| BSP_PIN_I2C_SCL | 48 | 原理图 | 原理图 IO48 (SCL) |
| BSP_PIN_TOUCH_RST | 7 | 原理图 | 原理图 IO7 (EPD_TP_RST) |
| BSP_PIN_TOUCH_INT | 21 | 原理图 | 原理图 IO21 (EPD_TP_INT) |
| BSP_PIN_RTC_INT | 5 | 原理图 | 原理图 IO5 (RTC_INT) |
| BSP_PIN_SD_CLK | 39 | 原理图 | 原理图 IO39 (SD_CLK) |
| BSP_PIN_SD_MISO | 40 | 原理图 | 原理图 IO40 (SD_MISO) |
| BSP_PIN_SD_MOSI | 41 | 原理图 | 原理图 IO41 (SD_MOSI) |
| BSP_PIN_I2S_MCLK | 14 | 原理图 | 原理图 IO14 (I2S_MCLK) |
| BSP_PIN_I2S_SCLK | 15 | 原理图 | 原理图 IO15 (I2S_SCLK) |
| BSP_PIN_I2S_ASDOUT | 16 | 原理图 | 原理图 IO16 (I2S_ASDOUT) |
| BSP_PIN_I2S_LRCK | 38 | 原理图 | 原理图 IO38 (I2S_LRCK) |
| BSP_PIN_I2S_DSDIN | 45 | 原理图 | 原理图 IO45 (I2S_DSDIN) |
| BSP_PIN_PA_EN | 42 | 原理图 | 原理图 IO42 (PA_EN) |
| BSP_PIN_PA_CTRL | 46 | 原理图 | 原理图 IO46 (PA_CTRL) |
| BSP_PIN_BAT_ADC | 4 | 原理图 | 原理图 IO4 (BAT_ADC) |
| BSP_PIN_BAT_CTRL | 17 | 原理图 | 原理图 IO17 (BAT_Control) |
| BSP_PIN_BAT_KEY | 18 | 原理图 | 原理图 IO18 (BAT_KEY) |
| BSP_PIN_BTN_BOOT | 0 | 原理图 | 原理图 IO0 (BOOT0) |

**已知缺口**：
- SD_CS 选通引脚未在原理图 U8 映射表中明确标记（只在 SD 卡座标注并注有 R41 NC），需实测或进一步查证。
- 触摸屏 IC 具体型号及 I2C Slave Address 未在手册/原理图中明示。
- 墨水屏全刷/局刷具体耗时及 custom LUT 波形表（默认使用 SSD1681 OTP 内置 LUT）。

## 4. 存疑与冲突

### 4.1 v0.1.0 6 个 EPD 引脚撤回（详见 CHANGELOG v0.2.0）

`bsp_pins.h` v0.1.0 中将 EPD 引脚定义为 BUSY=13, RST=12, DC=11, CS=10, CLK=9, DIN=8。
**经查原理图，此定义完全错误，系将引脚号倒置与位移所致。**
原理图 U8 IO 映射表明确给出：
- IO8: EPD_BUSY
- IO9: EPD_RST
- IO10: EPD_D/C
- IO11: EPD_CS
- IO12: EPD_SCLK
- IO13: EPD_SDI

已在 v0.2.0 中更正为原理图确切值。

### 4.2 BUSY 信号极性确认

根据 `1.54inch_e-paper_V2_Datasheet.pdf` Note 1.5-4 规定："When Busy is High the data will not be issued to the module... Busy pad will output high during operation."
**确定 BUSY 为高有效（High = Working/Busy, Low = Idle/Ready）。** 之前软件中若等待 Low 有效将导致永久死等。

### 4.3 局刷区域 X 轴 8 像素对齐约束

根据 Datasheet `Set RAM X-address counter (0x44)` 寄存器说明：
X 起始/结束地址 `XSA[5:0]` / `XEA[5:0]` 独立以 1 字节（8 像素）为单位。
**确定局刷区域在 X 轴方向必须按 8 像素对齐。**

### 4.4 SD 卡 CS 信号存疑

原理图 SD 模块电路中，SD_CS 标有 R41 NC 挂载到 IO41(SD_MOSI) 或其他控制线上，但在 U8 IO 映射表中未单独列出 `SD_CS` 的 GPIO。因此 `bsp_pins.h` 中暂未强制定义 `BSP_PIN_SD_CS`，记入已知缺口。

## 5. 本板与 0.85 的结构性差异

- 墨水屏无实时刷新与背光：`BSP_UI_REALTIME=0`、`BSP_HAS_BACKLIGHT=0`。
- 所有 UI 操作在缓冲区累积，`bsp_ui_flush()` 是唯一物理刷屏出口。
- 挂载 I2C 触摸屏与 RTC(PCF85063)、温湿度(SHTC3)；支持 I2S 音频 (ES8311 Codec + PA)。
