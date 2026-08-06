# [0.2.1] - 2026-08-06

审查 v0.2.0 那一轮取证时发现三处**记载与代码不符**，本条目只做更正，不动任何引脚值。

**级别判定**：PATCH ①（文档措辞与不实记载更正；引脚值、能力宏、接口行为均未变动）。

### 更正

- **v0.2.0 的「新增」段声称补充了 `BSP_HAS_TOUCH=1`、`BSP_HAS_AUDIO_OUT=1`、
  `BSP_HAS_SDCARD=1`、`BSP_HAS_BATTERY=1` 四个能力宏 —— 这件事从未发生。**
  该次提交对 `bsp_caps.h` 的改动只有版本号一行，这四个宏至今全是 `0`。
  **代码是对的**（接口未实现就该是 0），错的是 CHANGELOG。该行已删除并留注记。
- `docs/SOURCES.md` §2 跟着写「`bsp_caps.h` 中 `BSP_HAS_TOUCH=1` 仅代表引脚与外设存在」，
  同样与代码不符，且把能力宏的语义说错了。已改为：维持 `0`，并援引 VERSIONING.md §2.1
  「有此外设**且 `bsp_*` 接口已实现**」。
- `docs/hardware_config.md` 同一处误述（四个宏「=1」+「draft 阶段含义是有外设+引脚已取证」）
  一并改正，并写明 `[REF]` 说的是引脚取证，与能力宏是两回事。

> 三处文档说同一件不存在的事，而 `bsp_caps.h` 一直是对的 —— 典型的真值漂移：
> 事实写在四个地方，改代码时只有代码是准的。

### 变更

- `docs/SOURCES.md` §2「官方 Demo 代码包」一行改写。原文记「未找到官方打包的 Demo zip 链接」，
  字面没说谎（确实不是 zip），但读起来像「没有官方示例代码」。实际 Resources 页第 3 节
  白纸黑字列着「ESP32-S3-ePaper-1.54 Demo (GitHub)」（见 `docs/refs/wiki-text/wiki_05_resources.txt`）。
  按 SOURCE_HARVESTING §4.1，**抓取失败/未去取只能记「没拿到」，不能写成资料不存在**。
  已改为明确标注「存在，本轮未取」，并写明它是可信度阶梯第 3 层、
  三个已知缺口很可能都在其中。
- §2「电池分压电阻准确阻值」一行补上不定义 `BSP_BAT_ADC_RATIO` 的理由（§4.5 缺就缺着）。

### 未验证 / 遗留

- **下一轮必须补取官方 GitHub Demo** —— 同批次的 amoled_206 正是靠在线读该仓库的
  `pin_config.h` 完成原理图互证的，两块板对同类资料用了不同标准。
- SD_CS 归属、触摸 IC 型号与 I2C 地址、LUT 波形表三项仍是缺口。
- 本板无实物，全表无一 `[OK]`，成熟度停在 draft。

# [0.2.0] - 2026-08-06

**级别判定：本应 MAJOR ②（引脚值修正），因 draft 降为 MINOR，见 VERSIONING.md §3.1.1。**

以官方原理图 ESP32-S3-Touch-ePaper-1.54-Schematic 及官方 Datasheet 1.54inch e-Paper V2 为基准重建全部引脚与关键逻辑参数。

### 撤回

| 参数 | 旧值 | 新值 | 撤回理由 |
|---|---|---|---|
| BSP_PIN_EPD_BUSY | 13 | 8 | 8 在原理图 U8 映射表上是 EPD_BUSY，13 是 EPD_SDI |
| BSP_PIN_EPD_RST | 12 | 9 | 9 在原理图上是 EPD_RST，12 是 EPD_SCLK |
| BSP_PIN_EPD_DC | 11 | 10 | 10 在原理图上是 EPD_D/C，11 是 EPD_CS |
| BSP_PIN_EPD_CS | 10 | 11 | 11 在原理图上是 EPD_CS，10 是 EPD_D/C |
| BSP_PIN_EPD_CLK | 9 | 12 | 12 在原理图上是 EPD_SCLK |
| BSP_PIN_EPD_DIN | 8 | 13 | 13 在原理图上是 EPD_SDI |

**旧值为典型的错误配置（引脚逆序与错位）。**
`bsp_pins.h` v0.1.0 的 7 个宏标注为 `[DOC]`，无权威来源依凭。

### 新增

- EPD 供电开关：`BSP_PIN_EPD_PWR_EN=6` (IO6 EPD3V3_EN)。
- EPD 逻辑控制特性：
  - `BSP_EPD_BUSY_ACTIVE_HIGH=1`：Datasheet 确认为高有效 (High=Busy)。
  - `BSP_EPD_PARTIAL_8PIXEL_ALIGN=1`：Datasheet 确认 RAM X 寻址 (0x44) 必须按 8 像素/1 字节对齐。
- I2C 总线与外设：`SDA=47`, `SCL=48`；触摸屏 `TOUCH_RST=7`, `TOUCH_INT=21`；RTC `RTC_INT=5`。
- Micro SD (TF) 卡：`SD_CLK=39`, `SD_MISO=40`, `SD_MOSI=41`。
- 音频 (I2S Codec ES8311 + PA)：`I2S_MCLK=14`, `SCLK=15`, `ASDOUT=16`, `LRCK=38`, `DSDIN=45`, `PA_EN=42`, `PA_CTRL=46`。
- 电源/电池：`BAT_ADC=4`, `BAT_CTRL=17`, `BAT_KEY=18`。

> ⚠️ **本条目原有一行不实记载，v0.2.1 已删除**：曾写「`BSP_HAS_TOUCH=1`、`BSP_HAS_AUDIO_OUT=1`、
> `BSP_HAS_SDCARD=1`、`BSP_HAS_BATTERY=1` 能力定义补充」，而本次提交对 `bsp_caps.h`
> 的改动只有版本号一行，这四个宏至今全是 `0`。详见 v0.2.1 的「更正」段。

### 变更

- `docs/SOURCES.md` 全面补全：11 项已获取资料及本地路径登记，补全参数来源对照表及 §4 存疑与冲突分析。
- `docs/hardware_config.md` 扩充为完整外设验证总表与实机验证指南。
- `docs/refs/archive.json` 刷新，填充缺失的 url/kind/note 字段。
- `bsp_caps.h` 版本号更新为 v0.2.0。

### 未验证 / 遗留

- **全部**。本板无实物，全表无一 `[OK]`，成熟度停在 draft。
- SD_CS 选通引脚未在原理图 U8 映射表中明确标记，记入已知缺口。
- 触摸屏 IC 型号及 I2C Slave Address 未标明。

# [0.1.0] - 2026-08-05
- 骨架建立 (draft)
