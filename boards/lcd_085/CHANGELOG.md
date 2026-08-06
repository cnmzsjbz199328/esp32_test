# [0.10.1] - 2026-08-06

**级别判定**：PATCH ①（仅文档措辞；无任何值、标记或代码变化）。

### 更正

`SOURCES.md` §2 的 GC9107 手册一条，「找过哪些地方」列原本写的是「未查找」。
本轮实际查了，如实记录查法与结果：
- 本板 9 份已入仓 PDF 的**全部链接注解**抽了一遍，无 GC9107 直链；
- `files.waveshare.com/wiki/common/` 下按四种常见命名探测，均 404。

并补一条警示：**这只说明我们没找到，不是「这份手册不存在」**
（SOURCE_HARVESTING §4.1 —— 本仓库在 `touch_lcd_154` 上正是这么把
一张 48 行的引脚表说成「wiki 没有引脚表」的）。

值得记的对比：其它四块板的驱动 IC 手册（CO5300 / FT3168 / ST7789P3 /
CST816S / ES8311 / ES7210）都挂在 Waveshare 的 `wiki/common/` 下，
**只有 GC9107 没有**。这是 Waveshare 侧的空缺，换个渠道可能有。

本板显示已六次实机 `[OK]`，这条缺口的实际影响仅限于
「想改初始化寄存器时无据可依」——不影响任何现有结论。

### 未验证 / 遗留

- 与 v0.10.0 相同，未新增或消解任何遗留项。
- `BSP_BAT_ADC_RATIO=3.0f` 仍是官方源码值而非本板标定值（§4.2）。
- v0.10.0 的 SD 接口抽取仍未经实机回归。

# [0.10.0] - 2026-08-06

`tools/check_status_sync.py` 新增的 R6 报出：`BSP_HAS_SDCARD=1`，但本板目录下
没有任何 `bsp_sd_*` 函数定义。

**这一条的正解不是撤回能力宏。** 本板的 TF 卡是**真的能用的** —— 六个引脚全是 `[OK]`，
commit `20fd930` 起实测 SDHC 32GB 挂载成功。把宏降到 0 会写下一句与实机结论相反的话，
那是反向的可信度污染（同 `check_status_sync.py` 开头那条设计说明）。
真正缺的是**接口**：SD 逻辑一直裸写在 `selftest.cpp` 里，没有走 `bsp_*`。

所以本次是补接口，不是降能力。与 `geek` v0.3.0 / `amoled_206` v0.3.0 那两条
方向相反 —— 那两块板是「有外设没实现」，本板是「实现了没抽出来」。
R6 报的是同一个症状，成因不同，改法也就不同：**先看外设到底能不能用，再决定改哪边。**

**级别判定**：MINOR ②（新增本板专属接口）。抽取本身是 PATCH ②（内部重构，
行为与参数均不变），取两者较高者。**没有任何引脚值、`[OK]` 标记发生变化。**

### 新增

- `sdcard.h` / `sdcard.cpp`：`bsp_sd_init` / `_deinit` / `_ready` / `_size_mb`。
  内容自 `selftest.cpp` 原样抽出，**自检输出逐字不变**（`setPins failed` / `mount failed`
  / `%llu MB` 三个分支与严重级 FAIL / WARN / PASS 全部保持）。
  为保住 FAIL 与 WARN 的区分，`bsp_sd_init` 返回 `bsp_sd_status_t` 而不是 `bool`
  —— 引脚配不上是接线/配置错，挂不上多半只是没插卡，用 `bool` 会把两者压成一个。
  这也是本板与 `touch_lcd_154` 同名接口签名不同的唯一原因。
- 无参 `SD_MMC.begin()` 改写为 `begin("/sdcard", false, false)`。**三个值与 Arduino
  的默认值逐一相同，行为不变**，写出来只是为了不吃默认值 —— 尤其是 `format_if_empty`：
  挂不上时把用户卡格式化掉是这段代码能造成的最大伤害，而它与「没插卡」只差一个参数。

### 未验证 / 遗留

- **本次改动未经实机回归。** 抽取是逐行搬运且自检输出逐字对齐，但本板的 `[OK]`
  是烧录烧出来的，代码动过就该重新烧一遍。下次上机时连 `BSP_BAT_ADC_RATIO`
  的标定（`SOURCES.md` §4.2）一起做。
- 与 `touch_lcd_154/sdcard.h` 相比，本板**故意少三样**，均已在 `sdcard.h` 注明：
  `bsp_sd_type()`、`init` 里的 `CARD_NONE` 兜底（挂上空壳时本板仍报 PASS 0 MB）、
  `bsp_sd_rw_check()`（`cardSize()` 只证明卡认出来了，证明不了四根数据线都通）。
  三样都是真实的改进，但都会改变已实机验证过的自检行为，而本次是纯抽取重构。
  要补就单独一版、连实机回归一起做。
- 自检项计数仍为 11，未增未减。

# [0.9.3] - 2026-08-06

审查 v0.9.2 补建 `SOURCES.md` 那一轮时发现两处来源登记问题，本条目只改文档与注释。

**级别判定**：PATCH ①（注释与文档措辞；**没有任何引脚值、能力宏或 `[OK]` 标记发生变化**）。

### 更正

- `bsp_pins.h` 的 `BSP_PIN_BAT_ADC` 行内注释在 v0.9.2 被从
  「ADC1_CH0，官方 **bsp_power_manager.c** 确认」改成了「ADC1_CH0，官方 **Demo** 确认」，
  已恢复。那次是为了让新写的 §3 表格对齐而**改代码去迁就文档** —— 方向反了，
  该改的是表格；而且 `SOURCES.md` §1 #8 明明记着读过 `bsp_power_manager.c`，
  精确的文件名引用被换成了模糊的「Demo」。§3 的「位置」列同步改回，逐字一致。
- `SOURCES.md` §3 的「来源」列与自己的「位置」列打架：`BSP_BAT_ADC_RATIO` 来源记「实机」，
  位置列却写着「官方源码即为 ×3.0」；`BSP_PIN_BAT_ADC` 同理。已如实改为
  「官方源码」与「实机+官方源码」，并在 §3 表头加警示、在 §4.2 记录这个冲突。
- **`[OK]` 标记与值一律未动**（SOURCE_HARVESTING §7.3）。这里更正的是**来源登记**，
  不是结论本身 —— 混淆这两者正是 v0.9.2 那次改错代码的原因。

### 新增

- `docs/refs/demo/bsp_power_manager.c` / `.h` 入库（自 `archive/lcd_085/ESP32-S3-LCD-0.85-Demo.zip`
  的 `components/esp_bsp/` 摘出，照 SOURCE_HARVESTING §5.1「示例包里**实际引用过**的少数几个源文件」）。
  `check_status_sync.py` 的 R3 要求 §3 引用的文件必须真实存在 —— **这正是 v0.9.2 当初把
  「bsp_power_manager.c」改成「Demo」的动机：把引用改模糊来绕过校验器。**
  规程给的解法是入库，不是改措辞；校验器的提示原文也写着「若确实读过请入库或改记入 §2」。
- `SOURCES.md` §4.2：写明 `BSP_BAT_ADC_RATIO=3.0f` 是**官方源码值而非本板标定值**，
  逐条给出源码行号（第 130 行 `* 3.0`；第 15 行 `bat_adc_pin_ = GPIO_NUM_1`；
  第 91-93 行 `GPIO_NUM_1..10 ⇒ ADC_UNIT_1`），并给出消掉这条存疑所需的实测步骤
  （已知端电压电池回算分压比）。

### 未验证 / 遗留

- 上一版遗留项（充电检测 GPIO3、电源锁存实战、BLE、四麦 TDM）原样保留。
- 新增一项：电池分压比从未在本板标定过。

# [0.9.2] - 2026-08-06

补建 `docs/SOURCES.md` 资料来源档案，完成 45 个硬件参数/宏的来源登记与 7 份入仓 PDF 原件及官方原理图的交叉核对。

**级别判定**：PATCH（纯文档与来源登记，无引脚参数改动，无能力宏变动）。

### 新增
- `docs/SOURCES.md`：建立 45 个宏的来源登记表，核对并记录官方文档已知 3 处错误裁决（KEY/PWR 颠倒、offset 2/1 错、SD 写成 SPI）。
- `docs/refs/ESP32-S3-LCD-0.85-Schematic.pdf`：入库官方原理图原件。
- `docs/refs/archive.json`：收录并填齐 `archive/lcd_085/` 原件仓的 URL、kind 与 note 说明。

### 变更
- `docs/hardware_config.md`：补充 `docs/SOURCES.md` 索引链接。

### 未验证 / 遗留
- 本次为纯文档补建，未进行实机验证。
- 上一版遗留项（充电检测 GPIO3、电源锁存实战、BLE、四麦 TDM）原样保留。

# [0.9.1] - 2026-08-06

补上 `bsp_audio_init()` 的调用点。**本板的音频从重构起就是死的。**

**级别判定**：PATCH ③（实现 bug 修正，无参数、无接口、无能力宏变动）。
引脚一个没动，`bsp_pins.h` 未被触碰。

### 修复
- `src/main.cpp`：`setup()` 里新增 `bsp_audio_init(16000, 75)` 与 `bsp_mic_init(24)`，
  由 `BSP_HAS_AUDIO_OUT` / `BSP_HAS_AUDIO_IN` 保护。

  **全仓库此前没有任何地方调用这两个函数**（只有定义）。后果不是编译错误，
  而是 `s_ready` 恒为 false：开机不响、`bsp_audio_tone()` 直接 return、
  自检的 `Audio` 与 `Mic` 两项必报 FAIL —— 而 `audio.cpp` / `mic.cpp` 本身完好无损。

  v0.9.0 的「补齐重构中丢失的自检项（…音频 / 麦克风），恢复 11 项计数」
  恢复的是**汇报**，不是**初始化**。11 项确实回来了，其中两项注定失败。
  这也说明当时那次「恢复」是对着代码数出来的，不是对着实机日志数出来的。

  同一个坑在隔壁 `esp32-system-embedded` 项目的实机上撞过并已修好，
  那边 `src/main.cpp` 的注释原话：「Until this ran, the board had a working
  speaker that nothing had ever powered up — every "no audio" symptom was
  this line's absence, not a missing decoder.」

  放在 `main` 而非 `bsp_board_init()`：初始化外设是应用的决定（要不要用音频、
  用多高采样率），`bsp_board_init()` 的职责是让板子活下来（电源锁存）。

### 标注（无行为变化）
- `audio.cpp` / `audio.h`：给 `bsp_audio_deinit()` 加地雷警告。
  `i2s_driver_uninstall()` 在别的任务占着 core 0 时会卡在 spinlock 出不来，
  中断看门狗复位，Saved PC 落在 `xPortEnterCriticalTimeout`。
  隔壁项目实机撞过：单任务下侥幸能跑，一接上网络电台必然死机。
  **当前固件单任务所以没炸 —— 没炸不等于安全。**
  换采样率尤其不要走 deinit + init，用 `i2s_set_clk()` 只重算时钟。

### 未验证 / 遗留
- **本次修复未在实机验证。** 判据很直接：烧录后开机应听到 523/659/784Hz 三声，
  自检 `Audio` / `Mic` 应由 FAIL 转 PASS。听不到就是这块板真的有别的问题了。
- 重构后的整体实机回归仍未做，`baseline/` 里依旧只有 `size_before.txt`。
- 上一版其余遗留项（充电检测、电源锁存实战、BLE、四麦 TDM）原样保留。

# [0.9.0] - 2026-08-05

> ⚠️ **成熟度降级：verified → draft。** 引脚参数没有任何改动（重构前后 45 个常量逐一比对全等），
> 降级的原因是**重构后的代码从未在实机上跑过**，不满足 [VERSIONING.md §4](../../docs/VERSIONING.md)
> verified 准入条件 ① 与 ④（无实机验证记录、无自检日志存档）。
> 重新完成实机回归并留下 `baseline/selftest_after.log` + 标定图后，方可升回 `v1.0.0 / verified`。

### 变更
- 重构并迁移至 `boards/lcd_085/`
- 引脚定义添加 `BSP_PIN_` 前缀
- 抽出纯芯片驱动 `lib/es7210`
- 修正 6 处文档与注释自相矛盾
- 补齐重构中丢失的自检项（I2C 扫描 / 按键空闲 / 电源 / 音频 / 麦克风），恢复 11 项计数
- 为 `BSP_LCD_SPI_HOST`/`SPI_FREQ`/`I2C_FREQ`/`I2S_RATE`/`I2S_MCLK_MULT` 补状态标记（值未变）

### 撤回的声明
- 原 `[1.0.0]` 条目中「自检结果 11 PASS / 0 WARN / 0 FAIL」的验证快照已撤回。
  该数据从未产生过 —— 当时重构后的固件只剩 6 项自检，且证据栏指向的是体积文件而非自检日志。
  相关尾注见 commit `c0a7455`，已在本次修复中一并作废。

### 已保留的实机验证结论（重构前，仍然有效）
`bsp_pins.h` 中的 `[OK]` 标记来自 `44b56cf`..`20fd930` 六次真实实机验证，**不随本次降级撤销**：
KEY=GPIO4 / PWR=GPIO5（文档写反，实按确认）、音频放音链路、WS2812B 跑灯、
ES7210 录音电平、SD_MMC 4-bit 挂载 32GB SDHC、电池分压 ×3.0。

### 未验证 / 遗留
- **重构后的整体实机回归**：本次最大的遗留项。需烧录后抓完整串口日志与标定图，
  与 `baseline/` 比对（目前 `baseline/` 内只有 `size_before.txt`，缺 `selftest_before.log`）
- 充电检测 GPIO3：需放电至 4.0V 以下再插 USB 复测（满电时无法证伪）
- 电源锁存实战：长按 PWR 断电仅在 USB 供电下试过，纯电池供电未实测
- BLE：与 WiFi 共射频，未单独验证
- 四麦 TDM：当前仅 MIC1+MIC2，3/4 声道时隙配置未做

### 版本号说明
按 [VERSIONING.md §4](../../docs/VERSIONING.md) 表格「draft 对应 `v0.x.y`」，本板降为 `v0.9.0`。
§4.1 另有一条「降级必须伴随 MAJOR 版本升级」与之冲突，处理依据见
[docs/FINDINGS.md](../../docs/FINDINGS.md) 第 5 条。
历史 tag `lcd_085/v1.0.0`、`lcd_085/v1.1.0` 保留不动（不改写历史）。
