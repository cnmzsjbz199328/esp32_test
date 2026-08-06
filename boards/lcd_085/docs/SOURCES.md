# Waveshare ESP32-S3-LCD-0.85 资料来源档案

> 本档案只记录**实际拿到并读过**的资料。未获取的一律进第 2 节，不得出现在第 1、3、4 节。
> 第 3 节的「位置」列必须与 `bsp_pins.h` 行内标记文字逐字一致 —— `tools/check_status_sync.py` 会交叉比对。

## 1. 已获取的资料

| # | 类型 | 名称/URL | 获取日期 | 本地路径 | 是否读完 |
|---|---|---|---|---|---|
| 1 | Wiki 主页 | https://docs.waveshare.com/ESP32-S3-LCD-0.85 | 2026-08-06 | — | 是（正文与结构图） |
| 2 | 官方示例 | https://github.com/waveshareteam/ESP32-S3-LCD-0.85/archive/refs/heads/main.zip | 2026-08-06 | — | 是（读完 Arduino 示例与 ESP-IDF 示例） |
| 3 | 原理图 PDF | https://files.waveshare.com/wiki/ESP32-S3-LCD-0.85/ESP32-S3-LCD-0.85-Schematic.pdf | 2026-08-06 | boards/lcd_085/docs/refs/ESP32-S3-LCD-0.85-Schematic.pdf | 是（单页原理图，电源、显示、音频、SD卡、按键与 45 个 GPIO 逐网络读完） |
| 4 | Wiki 子页 | AI 应用教程 (wiki-02-ai-application-tutorial.pdf) | 2026-08-06 | — | 是 |
| 5 | Wiki 子页 | 固件烧录与擦除 (wiki-03-firmware-flashing-and-erasing.pdf) | 2026-08-06 | — | 是 |
| 6 | Wiki 子页 | Resources & Documents (wiki-04-resources.pdf) | 2026-08-06 | — | 是（提取直链成功获取原理图与示例包） |
| 7 | Wiki 子页 | Development Environment Setup - Arduino (wiki-05-working-with-arduino.pdf) | 2026-08-06 | — | 是 |
| 8 | Wiki 子页 | Development Environment Setup - ESP-IDF (wiki-06-working-with-esp-idf.pdf) | 2026-08-06 | — | 是（读完 bsp_codec.c / bsp_power_manager.c 等板级支撑源文件） |
| 9 | Wiki 子页 | XiaoZhi AI Application Tutorial (wiki-07-xiaozhi-ai-application-tutorial.pdf) | 2026-08-06 | — | 是 |
| 10 | 官方示例源码 | `bsp_power_manager.c` / `.h`，摘自 #2 的 Demo 包 `example/ESP-IDF-5.5.1/01_factory/ESP32-S3-LCD-0.85/components/esp_bsp/` | 2026-08-06 | boards/lcd_085/docs/refs/demo/bsp_power_manager.c | 是（电池 ADC 通道选择与 ×3.0 换算的原文，见 §4.2） |

> 七份 wiki PDF 原件与 Demo 压缩包**未入库**，存放在不被跟踪的 `archive/lcd_085/`，
> 清单是被跟踪的 [refs/archive.json](refs/archive.json)（含字节数、sha256、来源 URL）。
> 校验跑 `python tools/harvest_pdf.py --verify lcd_085`。

## 2. 未能获取的资料

| 类型 | 找过哪些地方 | 影响 |
|---|---|---|
| GC9107 显示芯片完整数据手册 | v0.10.0 已查：本板 9 份已入仓 PDF 的**全部链接注解**抽了一遍，无 GC9107 直链；`files.waveshare.com/wiki/common/` 下按四种常见命名探测均 404 | 仅靠官方示例与 LovyanGFX 驱动参数，内部寄存器细节依赖库实现 |

> ⚠️ 上一行只说明**我们没找到**，不是「这份手册不存在」（SOURCE_HARVESTING §4.1）。
> 其它四块板的驱动 IC 手册（CO5300 / FT3168 / ST7789P3 / CST816S / ES8311）
> 都挂在 Waveshare 的 `wiki/common/` 下，GC9107 没有 —— 换个渠道（模组厂、
> LovyanGFX 上游的 Panel_GC9107 注释）可能有。本板显示已六次实机 `[OK]`，
> 这条缺口的实际影响仅限于「想改初始化寄存器时无据可依」。

## 3. 关键参数来源对照

本板 45 个宏在 `bsp_pins.h` 中全部标记为 `[OK]`。原理图与官方 Demo 源码作为辅助交叉核对来源。
「位置」列必须与 `bsp_pins.h` 行内注释逐字一致。

> ⚠️ **「来源」列写「实机」的，不都是实机测出来的。** `[OK]` 是本板六次实机烧录的整体结论，
> 但个别宏的证据其实是官方源码而非实测 —— 例如 `BSP_BAT_ADC_RATIO`（位置列自己写着
> 「官方源码即为 ×3.0」）与 `BSP_PIN_BAT_ADC`。这两行的「来源」列已改为如实标注，
> `[OK]` 标记本身按 SOURCE_HARVESTING §7.3 不动，冲突记入 §4.2。

| 参数 | 值 | 来源 | 位置 |
|---|---|---|---|
| BSP_PIN_LCD_SCLK | 38 | 实机 | [OK] |
| BSP_PIN_LCD_MOSI | 39 | 实机 | [OK] |
| BSP_PIN_LCD_MISO | -1 | 实机 | 只写，不接 |
| BSP_PIN_LCD_DC | 45 | 实机 | [OK] |
| BSP_PIN_LCD_RST | 40 | 实机 | [OK] |
| BSP_PIN_LCD_CS | 21 | 实机 | [OK] |
| BSP_PIN_LCD_BL | 46 | 实机 | 高电平点亮 |
| BSP_LCD_SPI_HOST | SPI2_HOST | 实机 | 随显示链路整体验证（标定图正常） |
| BSP_LCD_SPI_FREQ | 40000000 | 实机 | 该频率下实机无花屏，未上探极限 |
| BSP_LCD_W | 128 | 实机 | 物理宽 |
| BSP_LCD_H | 128 | 实机 | 物理高 |
| BSP_LCD_MEM_W | 132 | 实机 | GRAM 列数 |
| BSP_LCD_MEM_H | 160 | 实机 | GRAM 行数 |
| BSP_LCD_OFFSET_X | 0 | 实机 | 面板窗口 = GRAM 第 0~127 列 |
| BSP_LCD_OFFSET_Y | 32 | 实机 | 面板窗口 = GRAM 第 32~159 行 (160-128) |
| BSP_LCD_INVERT | false | 实机 | 初始化表已是正常极性，true 会整体反色 |
| BSP_LCD_RGB_ORDER | false | 实机 | false = BGR |
| BSP_PIN_BTN_BOOT | 0 | 实机 | 空闲上拉=1、按下=0 已实测 |
| BSP_PIN_BTN_KEY | 4 | 实机 | 实测：物理 KEY 键 = GPIO4 |
| BSP_PIN_BTN_PWR | 5 | 实机 | 实测：物理 PWR 键 = GPIO5 |
| BSP_PIN_PWR_LATCH | 2 | 实机 | OUTPUT，必须尽早拉高，否则电池供电会断电 |
| BSP_PIN_BAT_ADC | 1 | 实机+官方源码 | ADC1_CH0，官方 boards/lcd_085/docs/refs/demo/bsp_power_manager.c 确认 |
| BSP_BAT_ADC_RATIO | 3.0f | 官方源码 | 官方源码即为 ×3.0，非估算值 |
| BSP_PIN_CHARGE_STAT | 3 | 实机 | INPUT_PULLUP，低电平 = 正在充电 |
| BSP_PIN_I2C_SDA | 42 | 实机 | 扫描到设备，引脚确认 |
| BSP_PIN_I2C_SCL | 41 | 实机 | [OK] |
| BSP_I2C_FREQ | 400000 | 实机 | 该频率下扫描到 0x18/0x40，通信正常 |
| BSP_ES8311_ADDR | 0x18 | 实机 | 扫描确认在线（放音编解码器） |
| BSP_ES7210_ADDR | 0x40 | 实机 | 扫描确认在线（四麦阵列编解码器） |
| BSP_PIN_I2S_MCLK | 8 | 实机 | 放音实机出声，整条链路验证通过 |
| BSP_PIN_I2S_BCLK | 9 | 实机 | [OK] |
| BSP_PIN_I2S_LRCK | 10 | 实机 | 官方名 I2S_LRC |
| BSP_PIN_I2S_DOUT | 12 | 实机 | ESP32 → 编解码器（放音） |
| BSP_PIN_I2S_DIN | 11 | 实机 | 编解码器 → ESP32（录音），电平表实测有响应 |
| BSP_PIN_PA_CTRL | 7 | 实机 | 功放使能，高电平开 |
| BSP_I2S_RATE | 16000 | 实机 | 官方放音/录音均用 16kHz，实机出声验证 |
| BSP_I2S_MCLK_MULT | 256 | 实机 | MCLK = 256 × fs，实机出声验证 |
| BSP_PIN_SD_CLK | 16 | 实机 | commit 20fd930 + 实测 SDHC 32GB 挂载成功 |
| BSP_PIN_SD_CMD | 15 | 实机 | [OK] |
| BSP_PIN_SD_D0 | 17 | 实机 | [OK] |
| BSP_PIN_SD_D1 | 18 | 实机 | [OK] |
| BSP_PIN_SD_D2 | 13 | 实机 | [OK] |
| BSP_PIN_SD_D3 | 14 | 实机 | [OK] |
| BSP_PIN_RGB_LED | 48 | 实机 | 跑灯实测正常 |
| BSP_RGB_LED_COUNT | 8 | 实机 | 逐颗点亮实测确认为 8 颗 |

**已知缺口**：无。

## 4. 存疑与冲突

### 4.1 官方文档已知的三处错误与实机验证裁决

1. **KEY / PWR 按键引脚颠倒**：
   - 官方文档/部分 Wiki 称 `KEY=GPIO5, PWR=GPIO4`。
   - 实机监视器按键测试证明：物理 KEY 键触发的是 GPIO4，物理 PWR 键触发的是 GPIO5。
   - 裁决：以实机 `[OK]` 结论为准，即 `BSP_PIN_BTN_KEY = 4`, `BSP_PIN_BTN_PWR = 5`。

2. **LCD GRAM 偏移量 (offset_x, offset_y)**：
   - 官方 Demo/文档写 `offset_x = 2, offset_y = 1`。
   - 原因：官方 Demo 基于 `Arduino_GC9107`，其 rotation=0 时 `MADCTL` 下发 `0xC8` (180° 翻转)，从 GRAM 另一端倒数偏移。
   - LovyanGFX 下 `getMadCtl(0)` 为 `0x00` (不翻转)，使用 `(2,1)` 会导致底部 32 行雪花及左右 2 列切边/雪花。
   - 裁决：以实机标定 `[OK]` 结论为准，即 `BSP_LCD_OFFSET_X = 0`, `BSP_LCD_OFFSET_Y = 32`。

3. **SD 卡总线模式**：
   - 官方旧版文档误写为 SPI 模式。
   - 原理图与实机挂载验证确认：板载 SD 卡使用 **SD_MMC 4-bit (SDIO)** 接口（D0=17, D1=18, D2=13, D3=14, CLK=16, CMD=15）。
   - 裁决：以实机 `[OK]` 结论为准，使用 `SD_MMC` 4-bit 驱动。

### 4.2 两个 `[OK]` 的证据其实是官方源码，不是实测

原文已入库为 [refs/demo/bsp_power_manager.c](refs/demo/bsp_power_manager.c)（§1 #10），逐条对得上：

- `BSP_BAT_ADC_RATIO = 3.0f` —— 源码第 130 行 `voltage_float = (voltage_int / 1000.0f) * 3.0;`。
  这是**官方源码**级证据（可信度阶梯第 3 层），本板从未用已知电压的电池回算标定过。
- `BSP_PIN_BAT_ADC = 1` —— 源码第 15 行 `gpio_num_t bat_adc_pin_ = GPIO_NUM_1;`，
  第 91-93 行按 `GPIO_NUM_1..10 ⇒ ADC_UNIT_1` 选单元。引脚本身随电池自检整体跑通，
  但「ADC1_CH0」这个通道归属来自源码。

两行的 `[OK]` 标记是 v0.9.2 之前就有的，按 SOURCE_HARVESTING §7.3
「**不要动任何 `[OK]` 的值**」原样保留，此处只记录冲突不改代码。

**要消掉这条，需要的实测是**：接一颗已知端电压的电池（万用表读数），
读 `BSP_PIN_BAT_ADC` 的 ADC 原始值，用 `V_bat / V_adc` 回算真实分压比，
与 3.0 比对。在此之前，`3.0f` 是**官方源码值**，不是本板标定值。
