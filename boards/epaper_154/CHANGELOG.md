# [0.5.0] - 2026-08-07

I2C 首轮失败后的窄范围探针版本。只改电源/复位/频率采证，不接入触摸、RTC、温湿度驱动，也不改变能力宏。

### 变更

- `bsp_board_init()` 拉高 `BSP_PIN_BAT_CTRL`，对齐官方流程里的 `BoardPower_VBAT_ON()`：官方 wiki 在 I2C 设备初始化前依次执行 `BoardPower_EPD_ON()`、`BoardPower_Audio_ON()`、`BoardPower_VBAT_ON()`。
- FT6336 复位时序改为官方 demo 的 `HIGH 100ms -> LOW 100ms -> HIGH 100ms`。
- I2C 探针增加三组串口输出：`VBAT off + 100kHz`、`VBAT on + 100kHz`、`VBAT on + 400kHz`。自检汇总取 VBAT on 下更好的结果。

### 判读边界

- 这仍然只是 ACK 探针：地址出现只能说明 I2C 总线与器件响应存在，不能证明触摸坐标、RTC 走时、SHTC3 读数正确。
- 实测三组探针仍全 miss：`VBAT off + 100kHz`、`VBAT on + 100kHz`、`VBAT on + 400kHz` 均未扫到 `0x38` / `0x51` / `0x70`。
- 下一步应回到资料/原理图/原厂固件层复核 I2C 引脚、电源域和板载器件是否被版本差异改变，而不是继续盲目扩展软件探针。

### 验证快照

| 项 | 值 |
|---|---|
| 验证日期 | 2026-08-07 |
| 硬件 | ESP32-S3-Touch-ePaper-1.54，MAC `ac:27:6e:d1:e8:bc` |
| 自检结果 | 4 PASS / 1 WARN / 1 FAIL |
| I2C 探针 | `vbat0 100k: -`，`vbat1 100k: -`，`vbat1 400k: -` |
| 证据 | `baseline/selftest_epaper_154.log` |

# [0.4.0] - 2026-08-07

首轮实机前预备固件。目标不是证明墨水屏已可显示，而是让换板后的第一份基础硬件证据可观测、可留档。

**级别判定：本应 MAJOR ②（已发布板级身份/构建参数修正），因 draft 降为 MINOR，
见 VERSIONING.md §3.1.1。**

### 撤回

| 参数 | 旧值 | 新值 | 撤回理由 |
|---|---|---|---|
| `BSP_BOARD_MODULE` | `ESP32-S3-WROOM-1` | `ESP32-S3-PICO-1-N8R8` | 2026-08-07 `esptool flash_id` 实测为 ESP32-S3-PICO-1，Embedded Flash 8MB + Embedded PSRAM 8MB |

### 新增

- `ui.cpp` 的 `bsp_ui_printf()` 增加串口镜像，且串口使用 128 字节本地缓冲，不跟随 32 字节屏幕行缓冲截断。此前自检结果只进内存缓冲，`bsp_ui_flush()` 又尚未接真实墨水屏驱动，导致烧录后串口只能看到版本行，看不到任何自检结论。
- 新增 `selftest.cpp`，首轮只跑 6 项：PSRAM / Flash / EPD 控制脚 / I2C / WiFi / Btn。
- I2C 只探预期三地址（FT6336/PCF85063/SHTC3），使用 ESP-IDF `i2c_master_cmd_begin(..., 20ms timeout)`，避免首轮未知总线状态上做全地址扫描导致自检卡死。
- `bsp_board_init()` 初始化 EPD 供电与控制脚、触摸复位/中断脚、RTC 中断脚、BOOT/PWR 输入。
- `BSP_I2C_FREQ=400000`，作为首轮 I2C 扫描频率，待实机确认后再转 `[OK]`。
- `platformio.ini` 的 `epaper_154` 环境补齐 8MB Flash / OPI PSRAM 构建参数。此前编译输出显示 `No PSRAM`，与实机 `ESP32-S3-PICO-1-N8R8` 不符。

### 验证快照

| 项 | 值 |
|---|---|
| 验证日期 | 2026-08-07 |
| 硬件 | ESP32-S3-Touch-ePaper-1.54，MAC `ac:27:6e:d1:e8:bc` |
| 识别工具 | esptool.py v4.11.0 via PlatformIO `tool-esptoolpy` |
| 芯片识别 | ESP32-S3-PICO-1 rev v0.2，Embedded Flash 8MB (GD)，Embedded PSRAM 8MB |
| 原厂备份 | `backup_epaper154_factory_20260807.bin`，8388608 bytes，SHA256 `E2BC675517B9C0F498BABB8B59E5ABC45994140088A059F0EEC515E2DD02BEDB` |
| 首轮自检 | 4 PASS / 1 WARN / 1 FAIL |
| 证据 | `baseline/selftest_epaper_154.log` |

### 判读边界

- EPD 项目前报 `WARN ... no-refresh` 是刻意的：它只确认 PWR/RST/CS 这几个 MCU 侧控制脚处在可测试状态，**不等于 SSD1681 初始化成功，也不等于屏幕可见刷新成功**。
- 本版不改 `BSP_HAS_TOUCH` / `BSP_HAS_SDCARD` / `BSP_HAS_AUDIO_*` / `BSP_HAS_BATTERY`。这些外设虽然已有引脚资料，但还没有对应 `bsp_*` 实现，仍不进入能力宏。

### 未验证 / 遗留

- 尚未有任何 `[OK]` 标记变更：首轮只证明固件可烧录、串口可观测、PSRAM/Flash/WiFi/按钮空闲读数可用。
- I2C 首轮未通过：预期 `0x38` / `0x51` / `0x70` 均无 ACK。后续需确认是否还有未拉高的外设电源/复位脚、I2C 引脚来源是否需复核、或是否需要降低频率到 100kHz。
- ePaper 显示刷新、BUSY 刷新中极性、触摸坐标、SD_MMC、RTC、SHTC3、电池 ADC、音频均未验证。

# [0.3.0] - 2026-08-06

取到官方 Demo 仓库 `github.com/waveshareteam/ESP32-S3-ePaper-1.54`（可信度阶梯第 3 层），
与原理图互证。**v0.2.1 记录的三条「已知缺口」一次全部解决**，其中两条的结论
与当初的提法相反 —— 不是补上了答案，是问题问错了方向。

**级别判定：本应 MAJOR ②（已发布引脚宏的语义修正），因 draft 降为 MINOR，
见 VERSIONING.md §3.1.1。GPIO 号一个都没变，变的是名字与总线形态。**

### 撤回

| 参数 | 旧值 | 新值 | 撤回理由 |
|---|---|---|---|
| BSP_PIN_SD_MISO | 40 | **改名** `BSP_PIN_SD_D0` = 40 | 本板 SD 走 SD_MMC 1-bit (SDIO) 而非 SPI，40 是 D0 不是 MISO |
| BSP_PIN_SD_MOSI | 41 | **改名** `BSP_PIN_SD_CMD` = 41 | 同上，41 是 CMD 不是 MOSI |

**这两条属于「来源错」，不是「推断错」。** 资料本身把话说歪了：原理图 U8 IO 映射表
就是把 IO40/IO41 标成 `SD_MISO` / `SD_MOSI` 的，SPI 味的命名。而官方驱动
`04_SD_Card/sdcard_bsp.cpp` 用 `sdmmc_slot_config_t` 且 `slot_config.width = 1`，
三根线是 CLK / CMD / D0。**信号名里的 MISO/MOSI 推不出总线形态**
（SOURCE_HARVESTING §4.3）。`lcd_085` 在同源的坑里栽过 —— 那次是官方文档把
SDIO 写成 SPI，照着写怎么都初始化不了。

### 已解决的缺口（v0.2.1 §3「已知缺口」三条）

| v0.2.1 的提法 | v0.3.0 的结论 |
|---|---|
| SD_CS 归属未明，需进一步查证 | **本板没有 SD_CS。** SDIO 总线上不存在这根线；原理图 SD_CS 处的 `R41 NC` 本身就是答案，不是待解的线索 |
| 触摸 IC 型号与 I2C 地址未明示 | **FT6336 @ 0x38**，INT=IO21 / RST=IO7（示例 `12_FT6336_Test/`） |
| LUT 波形未知，推测走 SSD1681 OTP 内置 | **不是 OTP。** 官方驱动自带两张表 `WF_Full_1IN54[159]` 与 `WF_PARTIAL_1IN54_0[159]`，经 `EPD_SetLut()` 下发。推测错了 |

前两条的价值不在答案本身，在于**缺口清单上写着的问题可能连问题都不成立**。
SOURCES.md §4.4 保留了原文与更正，没有删掉。

### 新增

- `BSP_TOUCH_I2C_ADDR` = 0x38、`BSP_RTC_I2C_ADDR` = 0x51、`BSP_SHTC3_I2C_ADDR` = 0x70
  （示例 `user_config.h`，三个器件挂同一条 I2C）。
- `BSP_SD_BUS_WIDTH` = 1（示例 `sdcard_bsp.cpp` `slot_config.width = 1`）。
- `BSP_EPD_SPI_FREQ` = 40000000。⚠️ 官方源码里这一行的注释写的是 10 MHz，
  与代码不符 —— **取代码值**，注释不会被编译。冲突已记入 SOURCES §4.6。
- `docs/refs/demo/` 入库四个官方源文件：`user_config.h`、`sdcard_bsp.cpp`、
  `epaper_driver_bsp.cpp`、`ft6336_bsp.cpp`（照 SOURCE_HARVESTING §5.1
  「示例包里**实际引用过**的少数几个源文件」）。

### 可信度提升（值未变）

`BSP_EPD_BUSY_ACTIVE_HIGH` 与 `BSP_EPD_PARTIAL_8PIXEL_ALIGN` 此前只有 Datasheet
一个来源，现在官方驱动独立吻合：
- `read_busy()` 是 `while(gpio_get_level(busy) == 1)`，注释 `//LOW: idle, HIGH: busy`；
- `EPD_SetWindows()` 下发 0x44 时写 `(Xstart>>3)`，像素寻址 `index = y*25 + (x>>3)`，
  源码注释 `//25是200/8`。

BUSY 写反会刷屏死等，8 像素对齐是 `bsp_ui_status()` 行定位抽象的架构前提 ——
这两条各拿到第二个独立来源，是本次最有分量的收获。
**但按 SOURCE_HARVESTING §1，互证不升级为 `[OK]`，只有实机可以。标记仍是 `[REF]`。**

### 未验证 / 遗留

- **`BSP_HAS_TOUCH` 仍为 0。** FT6336 的型号、地址、两个引脚现在全都取证到位，
  但本板没有任何 `bsp_touch_*` 实现。**取证到型号不等于有支持**
  （SOURCE_HARVESTING §4.7；amoled_206 v0.3.0 正是在这里栽的）。
- `BSP_EPD_BUSY_ACTIVE_HIGH` / `BSP_EPD_PARTIAL_8PIXEL_ALIGN` 目前**零使用点**。
  `ui.cpp` 60 行、`board.cpp` 29 行都还是骨架。现在拿到官方驱动了，
  接驱动的前置条件已满足 —— 但那是下一版的事，本版只做取证。
- 全刷/局刷的实际耗时（毫秒）只能实测。
- 电池分压电阻阻值原理图未标，仍不定义 `BSP_BAT_ADC_RATIO`。
- 无实物，全表无一 `[OK]`，成熟度维持 `draft`。
- FT6336 与 SSD1681 的完整数据手册未取，寄存器映射目前只有官方示例一个来源。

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
