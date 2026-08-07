# ESP32-S3-GEEK 资料来源档案

> 本档案只记录**实际拿到并读过**的资料。未获取的一律进第 2 节，不得出现在第 1、3、4 节。
> 第 3 节的「来源」必须与 `bsp_pins.h` 行内标记文字一致 —— `tools/check_status_sync.py` 会交叉比对。

## 1. 已获取的资料

| # | 类型 | 名称/URL | 获取日期 | 本地路径 | 是否读完 |
|---|---|---|---|---|---|
| 1 | 原理图 | ESP32-S3-GEEK V1.1 Schematic，https://files.waveshare.com/wiki/ESP32-S3-GEEK/ESP32-S3-GEEK-Schematic1.pdf | 2026-08-06 | boards/geek/docs/refs/ESP32-S3-GEEK-Schematic1.pdf | 是（单页，LCD/SD/排针/电源四块逐网络读完） |
| 2 | 官方示例 | ESP32-S3-GEEK-Demo.zip，https://files.waveshare.com/wiki/ESP32-S3-GEEK/ESP32-S3-GEEK-Demo.zip | 2026-08-06 | boards/geek/docs/refs/demo/ | 是（只摘了引脚与 LCD 初始化相关的 4 个文件：DEV_Config.h、LCD_Driver.h/.cpp、07_SD_Test.ino；全包 4543 项未通读） |
| 3 | Wiki 主页 | https://docs.waveshare.com/ESP32-S3-GEEK | 2026-08-06 | boards/geek/docs/refs/wiki-text/01-main.txt | 是（正文 + 两张图逐块判读） |
| 4 | Wiki 子页 | 同上 /Resources-And-Documents | 2026-08-06 | boards/geek/docs/refs/wiki-text/02-resources.txt | 是（33 条外链全部登记） |
| 5 | Wiki 子页 | 同上 /Development-Environment-Setup-Arduino | 2026-08-06 | boards/geek/docs/refs/wiki-text/03-arduino.txt | 是（92 页，只细读引脚与示例清单部分） |
| 6 | Wiki 子页 | 同上 /Development-Environment-Setup-ESP-IDF | 2026-08-06 | boards/geek/docs/refs/wiki-text/04-esp-idf.txt | 是 |
| 7 | Wiki 子页 | 同上 MicroPython 篇 | 2026-08-06 | boards/geek/docs/refs/wiki-text/05-micropython.txt | 是 |
| 8 | Wiki 子页 | 同上 Firmware Flashing 篇 | 2026-08-06 | boards/geek/docs/refs/wiki-text/06-flashing.txt | 是 |
| 9 | 图片 | 外壳丝印图（wiki 主页 Interface Description 整节就是这一张图） | 2026-08-06 | boards/geek/docs/refs/img/case-silkscreen-600x255.png | 是（放大 5 倍逐字读出三组排针标号） |
| 10 | 图片 | 板载资源编号图（对应主页 Onboard Resources 的 1~9 条） | 2026-08-06 | boards/geek/docs/refs/img/onboard-callouts-960x470.png | 是 |
| 11 | Datasheet | ST7789P3 Datasheet，https://files.waveshare.com/wiki/common/ST7789P3.pdf | 2026-08-06 | archive/geek/ST7789P3.pdf | 部分（276 页；只判读 Features 的 Frame Memory Size，寄存器章节未通读） |

> 六份 wiki PDF 原件与完整示例包**未入库**，存放在不被跟踪的 `archive/geek/`，
> 清单是被跟踪的 [refs/archive.json](refs/archive.json)（含字节数、sha256、来源 URL）。
> 校验跑 `python tools/harvest_pdf.py --verify geek`，理由与取舍见
> [docs/SOURCE_HARVESTING.md](../../../docs/SOURCE_HARVESTING.md) §5。
>
> ⚠️ **`wiki-01-main.pdf` 原件已丢失**（2026-08-06 本地目录整理时被清掉），
> 清单里保留为 `missing`。它的正文抽取与两张图仍在 `refs/` 内，
> 判读结论不受影响；但要回原文复查，只能重新打印该页面。

## 2. 未能获取的资料

| 类型 | 找过哪些地方 | 影响 |
|---|---|---|
| ST7789P3 **面板偏移的出处** | 手册已取（§1，276 页） | GRAM 240x320 已由手册背书（`[DOC]`→`[REF]`）。但**偏移 52/40 是面板贴合参数，不在驱动 IC 手册里**，仍只有官方示例一个来源 —— 手册解决不了这一半 |
| PCB 板载丝印实物照片 | 无实物 | 排针第 1 脚方向、TF 卡座朝向无法核对 |
| 实物 | 无 | 全表无一 `[OK]`，本板永远停在 v0.x |

> **本节不得写「wiki 没有引脚表」这类关于来源本身的否定判断。**
> 事实是：wiki 主页确实没有文本引脚表，但引脚**在原理图和外壳丝印图里**，
> 而原理图的下载直链就挂在 Resources 子页上。「主页没有」≠「资料没有」。

## 3. 关键参数来源对照

`[REF]` 在本板指「官方原理图 或 官方示例代码」，两者都是一手设计资料；
`[DOC]` 指「只有 wiki 正文或外壳丝印图说过」。
v0.5.0 起本板有实物，`[OK]` 表示本仓库固件已在实物上跑通过。

⚠️ **来源列与标记不是一回事。** 来源列记「这个值最初从哪抄来的」，
标记记「凭什么可以信它」。一根脚可以来源是原理图、标记是 `[OK]`
（值抄自原理图，而实机跑通过）—— 两列各说各的，不要合并。

| 参数 | 值 | 来源 | 位置 |
|---|---|---|---|
| BSP_PIN_LCD_SCLK | 12 | 实机+原理图 | 实物点亮并可重画校准图，显示链路整体验证 |
| BSP_PIN_LCD_MOSI | 11 | 实机+原理图 | 实物点亮并可重画校准图，显示链路整体验证 |
| BSP_PIN_LCD_MISO | -1 | 实机+原理图 | 只写不接，实机无需读回 |
| BSP_PIN_LCD_DC | 8 | 实机+原理图+示例 | 实物点亮并可重画校准图，显示链路整体验证 |
| BSP_PIN_LCD_RST | 9 | 实机+原理图+示例 | 实物点亮并可重画校准图，显示链路整体验证 |
| BSP_PIN_LCD_CS | 10 | 实机+原理图+示例 | 实物点亮并可重画校准图，显示链路整体验证 |
| BSP_PIN_LCD_BL | 7 | 实机+原理图+示例 | ledcWrite(140) 实物屏幕点亮 |
| BSP_LCD_BL_PWM | 1 | 原理图+示例 | 单点 duty=140 亮，亮度阶梯未观察 |
| BSP_LCD_SPI_HOST | SPI2_HOST | 示例 | 示例走默认 SPI 对象，S3 上即 FSPI |
| BSP_LCD_W | 135 | 示例 | 示例 LCD_WIDTH |
| BSP_LCD_H | 240 | 示例 | 示例 LCD_HEIGHT |
| BSP_LCD_MEM_W | 240 | Datasheet | ST7789P3 Datasheet: Frame Memory Size 240 x 320 x 18-bit |
| BSP_LCD_MEM_H | 320 | Datasheet | ST7789P3 Datasheet: Frame Memory Size 240 x 320 x 18-bit |
| BSP_LCD_OFFSET_X | 53 | 实机 | 实测 raw-y 可视区 [53,187]，两批盲测一致 |
| BSP_LCD_OFFSET_Y | 40 | 实机 | 实测 raw-x 可视区 [40,279]，两批盲测一致 |
| BSP_LCD_INVERT | true | 示例 | 示例 LCD_Init 发 0x21 INVON |
| BSP_LCD_MADCTL | 0x70 | 示例 | 示例 LCD_Init 发 0x36 = 0x70 |
| BSP_PIN_SD_CLK | 36 | 实机+原理图+示例 | 实物 SDHC 29827MB rwOK，小文件写入读回比对通过 |
| BSP_PIN_SD_MOSI | 35 | 实机+原理图+示例 | 实物 SDHC 29827MB rwOK，小文件写入读回比对通过 |
| BSP_PIN_SD_MISO | 37 | 实机+原理图+示例 | 实物 SDHC 29827MB rwOK，小文件写入读回比对通过 |
| BSP_PIN_SD_CS | 34 | 实机+原理图+示例 | 实物 SDHC 29827MB rwOK，小文件写入读回比对通过 |
| BSP_SD_SPI_HOST | SPI3_HOST | 实机+示例 | 随 SD 读写整体验证 |
| BSP_PIN_SD_SDIO_D1 | 33 | 原理图 | 原理图 SDIO_D1，SPI 模式下未用 |
| BSP_PIN_SD_SDIO_D2 | 38 | 原理图 | 原理图 SDIO_D2，SPI 模式下未用 |
| BSP_PIN_I2C_SDA | 16 | 丝印图 | 外壳丝印 SDA 16，原理图仅示 H1 接 GPIO16 |
| BSP_PIN_I2C_SCL | 17 | 丝印图 | 外壳丝印 SCL 17，原理图仅示 H1 接 GPIO17 |
| BSP_PIN_UART_TX | 43 | 丝印图 | 外壳丝印 TX 43，原理图 H2 接 U0TXD |
| BSP_PIN_UART_RX | 44 | 丝印图 | 外壳丝印 RX 44，原理图 H2 接 U0RXD |
| BSP_PIN_HDR_GPIO0 | 13 | 原理图 | pad readback OK，排针连通性待跨脚短接 |
| BSP_PIN_HDR_GPIO1 | 14 | 原理图 | pad readback OK，排针连通性待跨脚短接 |
| BSP_PIN_HDR_GPIO2 | 6 | 原理图 | pad readback OK，排针连通性待跨脚短接 |
| BSP_PIN_BTN_BOOT | 0 | 实机+原理图 | 实测 [btn] BOOT DOWN/UP |

**已知缺口**：SPI 时钟频率（示例用 Arduino 默认值，未显式设置）、ST7789P3 手册未取、
排针第 1 脚的物理方向、`BSP_LCD_MADCTL=0x70` 与偏移 52/40 的组合在 rotation≠0 下是否仍成立。

## 4. 存疑与冲突

### 4.1 v0.1.0 的四个值已撤回（详见 CHANGELOG v0.2.0）

`bsp_pins.h` v0.1.0 的 9 个宏全部注为「[DOC] Wiki Hardware Pinout」。
**wiki 上不存在名为 "Hardware Pinout" 的章节** —— 六个子页面全文抽取后逐一搜过。
其中 4 个值与原理图冲突：

| 参数 | v0.1.0 | 原理图 | 判定 |
|---|---|---|---|
| BSP_PIN_LCD_SCLK | 7 | 12 | 7 其实是 LCD_BL |
| BSP_PIN_LCD_MOSI | 6 | 11 | 6 其实是 H3 排针第 3 脚 |
| BSP_PIN_LCD_BL | 11 | 7 | 与 SCLK 互换 |
| BSP_PIN_BTN_KEY0 | 36 | 不存在 | 36 是 SD_SCK，且本板只有 BOOT 一个键 |

DC=8 / RST=9 / CS=10 / BOOT=0 四个歪打正着，与原理图一致。

**这不是「来源错」，是「推断错」**：来源标注指向一个并不存在的章节，说明当时的值
既非抄自 wiki，也非抄自任何登记过的资料。与 touch_lcd_154 v0.1.0 同一模式
（引用真实来源却写下与它无关的数字），此处更进一步 —— 连来源本身都是虚构的。

### 4.2 GPIO13 一脚两用

GPIO13 既是 H3 排针第 1 脚，又是 ESP32-S3 Arduino FSPI 的默认 MISO。
官方示例的 `SPI.begin()` 无参调用会把它占为 MISO。本板 LCD 只写不读，不受影响，
但**用户一旦想用排针的 GP13，必须显式给 SPI.begin() 传参**。已在 `bsp_pins.h` 就地标注。

### 4.3 wiki Arduino 篇的引脚不属于本板

`03-arduino.txt` 开头原文：「This tutorial uses the ESP32-S3-Zero as a reference example,
and all hardware code is based on its pinout.」

该页正文里出现的 `GPIO6` 等值是 **ESP32-S3-Zero 的**，不是 GEEK 的。
本档案未从该页取任何引脚值，引脚一律取自原理图与 `ESP32-S3-GEEK-Demo.zip` 内的
板级示例代码。**这一页是本板最大的一个陷阱**，后续任何人再读都要先看这句话。

### 4.4 面板控制器型号两说

主页规格表写 `ST7789`，Resources 页挂的手册是 `ST7789P3`。未取手册，无法判断
是同系列不同后缀还是页面笔误。对初始化序列可能有影响，记录待查。

### 4.5 wiki 主页的尺寸图文件名是 C6

主页 Dimensions 一节的图片文件名为 `ESP32-C6-GEEK-details-size.webp`
（该线索只在网页存档里可见，PDF 会丢掉文件名）。图上画的外形与 GEEK 一致，
不排除两板同壳共用一张图。**仅凭文件名不足以下结论**，记录存疑，不影响任何参数。

## 5. 本板与 0.85 的结构性差异

- U 盘形态，无电池、无音频、无蜂鸣器、无电源锁存 —— 是能力矩阵的试金石（E3）。
  原理图证实：供电是 USB VBUS → ME6217C33M5G LDO → 3V3，全板无充电电路、无电池座。
- 两条 SPI 总线并行：LCD 走 FSPI，TF 卡走 HSPI。0.85 上 SD 是 SDIO，本板是 SPI。
- 屏是 135x240 且必须加 GRAM 偏移(52,40)；0.85 与 1.54 都是正方屏零偏移。
  **偏移写错的症状是整屏错位而非编译失败** —— 与 0.85 那个 offset_y bug 同类。
