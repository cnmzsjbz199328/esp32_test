# [0.11.0] - 2026-08-06

取 ES8311 / ES7210 / CST816S 三颗芯片的官方手册（Resources 页直链）。
**v0.9.0 起挂着的「只做到读出来了，没做到认出来了」，对 ES8311 已经解决。**

**级别判定**：MINOR ②（新增本板专属参数宏）+ ③（可信度提升，值未变）。
没有任何引脚值变化。

### 新增

- `BSP_ES8311_CHIP_ID1` = 0x83、`BSP_ES8311_CHIP_ID2` = 0x11 ——
  ES8311 Datasheet `REGISTER 0XFD – CHIP, DEFAULT 1000 0011` 与
  `REGISTER 0XFE – CHIP, DEFAULT 0001 0001`，手册白纸黑字印出来的期望值。
- 自检的 Audio 项**从「打印」升级为「判定」**：chip-id 对不上直接报 FAIL
  （`id XXXX != 期望 8311`），而不是并进原来那条 WARN。
  理由是 0x18 上应答的东西不是 ES8311 属于**身份问题**，比「没听见声音」严重得多，
  混在同一条 WARN 里会被当成「反正要靠耳朵确认」而略过。

  v0.9.0 当初只敢打印不敢判，注释原话是「拿一个记忆里的期望值去判 PASS/FAIL，
  就是那个错误的 `[OK]` 换个形式再犯一次……等手册入档再谈身份确认」。
  **手册现在入档了，所以现在可以判 —— 差别不在于我更有把握，在于有了来源。**

### 可信度提升（值未变）

- `BSP_CST816_ADDR` = 0x15 的来源由「实机」变为「实机+Datasheet」：
  CST816S Datasheet 印着 "The 7-bit device address of the chip is generally 0x15"。
  此前只有实机观测 + wiki 载明，现在有一手手册背书。

### 未验证 / 遗留

- **CST816S 的 ChipID 期望值仍然没有。** 寄存器声明书给出了
  `ChipID@0xA7` / `ProjID@0xA8` / `FwVersion@0xA9` 三个身份寄存器，
  **但没印出该读到什么**。所以触摸这颗仍是「能读不能判」，与 ES8311 的处境不同。
  不要因为「CST816S 手册也拿到了」就顺手写一个期望值 —— 那正是这次避开的错误。
- **ES7210 拿到的 11 页是产品简介，不是寄存器手册**：没有寄存器表、
  没有 chip-id 寄存器、也没印出从机地址（只说 AD0/AD1 两脚决定 I2C 地址）。
  ES7210 的身份至今仍靠 wiki 载明 + 地址吻合。
  **四颗器件里，现在只有一颗做到了「认出来」。**
- 电池分压比 `3.0f` 仍是电路计算值，从未标定（需实物）。
- 背光 PWM：原理图已证硬件支持（GPIO46 → R8 10K → Q1 DMG1012T-7 栅极），
  代码仍走 `pinMode`+`digitalWrite`，是选择不做而非做不了。
- 本次改动**未经实机回归**：Audio 自检的判定分支变了，需要重新烧一遍确认
  真实硬件上 0xFD/0xFE 确实读回 0x83/0x11。

# [0.10.0] - 2026-08-06

补记 `bc1fcdf`「资料对撞与原理图补全取证」那一轮的版本与变更记录 —— 那次改了
`bsp_pins.h` 与 `docs/SOURCES.md` 却没有升版本、没有 CHANGELOG 条目，
`bsp_caps.h` / CHANGELOG / BOARD_MATRIX 三处同步一处都没做
（SOURCE_HARVESTING.md §6 收尾清单）。本条目一并补上并改正其中一处推导错误。

**级别判定**：MINOR ③（可信度提升且值未变）。

> VERSIONING.md §3.1 的 MINOR ③ 括号里只枚举了 `[DOC]`/`[REF]` → `[OK]`，
> 没有明写 `[DOC]` → `[REF]`。这里按该条的理由取值 ——「它虽不改值，
> 但改变了『这个参数能不能被信任』」：`BSP_BAT_ADC_RATIO` 从**照抄隔壁板的推定值**
> 变成**本板原理图实测电路**，正是这个语义。**没有任何引脚值发生变化，故无 `### 撤回` 段。**

### 更正

- `docs/SOURCES.md` §4.10 第 1 条的分压推导写反了上下臂：原文记「R32(100K) 上拉至 VBAT，
  R27(200K) 下拉至 GND」，公式又写成 `(R32+R27)/R27` 却代入 `(100K+200K)/100K`。
  两处错误恰好抵消，结论数值仍是 3.0 —— 但照那段文字重算会得到 **1.5**。
- 按文本坐标复核原理图（SOURCE_HARVESTING §3.2，不按阅读顺序）：
  `R27 200K±1% (y=351.7)` → `BAT_ADC (y=341.5)` → `R32 100K±1% (y=334.3)` → `GND (y=316.7)`，
  真实拓扑是 **VBAT — R27(200K) 上臂 — BAT_ADC 抽头 — R32(100K) 下臂 — GND**，
  比值 `(200K+100K)/100K = 3.0`。
- **值未变，变的是它的依据。** 这是「结论对、写下来的证据错」，属于
  SOURCE_HARVESTING §4.3「不要假装原理图说过它没说的话」那一类，不是来源错也不是推断错。
- `bsp_pins.h` 与 `SOURCES.md` §3 的行内文字同步改为「原理图上臂 R27(200K) + 下臂 R32(100K)」。

### 变更

- `BSP_BAT_ADC_RATIO` 的标记由 `[DOC]`（沿用 0.85 的 x3.0，本板未标定）升为 `[REF]`（本板原理图分压电路）。
- `docs/refs/archive.json`：补登记 `ESP32-S3-LCD-1.54-Schematic.pdf`（`kind: download` + 官方直链）。
  该文件此前只进了 `docs/refs/`，原件仓与清单里都没有 —— URL 仅存在于 SOURCES.md 的散文中，
  丢了就无法 `--fetch` 重建（geek 的 wiki 主页就是这么没的，见 SOURCE_HARVESTING §5.2）。
  原件同时存在于 `archive/` 与 `docs/refs/` 是 §5.1 对原理图的明文例外，非重复真值源。
- `docs/SOURCES.md`：8 份新入仓 wiki PDF 登记入 §1，§4.10 记录本轮对撞结论。

### 未验证 / 遗留

- 原理图带来的全部结论均为 `[REF]`，**本轮没有新增任何 `[OK]`**（本板音频/SD/电池仍未实测）。
- 背光 PWM：原理图证明硬件支持（GPIO46 → R8 10K → Q1 DMG1012T-7 栅极），
  但 `bsp_backlight_set()` 仍未按 LEDC 实现，也未实测。
- 分压比 3.0 是**电路计算值**，不是标定值。实测电池电压回算前不要当作已标定。

# [0.9.1] - 2026-08-06

跟随 `lcd_085` v0.9.1 的音频初始化修复，并补两处 SD 防御。

**级别判定**：PATCH ③（实现 bug 修正与防御性检查，无参数、无能力宏变动）。

### 变更
- `src/main.cpp` 新增的 `bsp_audio_init()` / `bsp_mic_init()` 调用同样作用于本板：
  开机现在会先发三声 beep，不必等到自检的 `Audio` 项才出声。
  `selftest.cpp` 里的那两次 init 保留不动 —— 幂等，且自检不该依赖调用方做过什么。
- `sdcard.cpp`：`SD_MMC.begin()` 的三个参数全部写明，不吃默认值。
  `format_if_empty` 当前默认恰好就是 `false`，但这个默认值不值得赌 ——
  挂不上时把用户卡里的东西格式化掉，是这段代码能造成的最大伤害，
  而它与「没插卡」之间只差一个参数。
- `sdcard.cpp`：`begin()` 成功后再查一次 `cardType() == CARD_NONE`。
  挂载层可能挂上一个空壳；不拦下来的话后面 `size_mb` 报 0、`rw_check` 失败，
  症状会被误读成「卡坏了」。两处都抄自隔壁 `esp32-system-embedded` 的实战版本。
- `audio.cpp` / `audio.h`：给 `bsp_audio_deinit()` 加地雷警告（详见
  `boards/lcd_085/CHANGELOG.md` [0.9.1]）。本板同样是单任务，同样没炸。

### 未验证 / 遗留
- 本版没有任何实机验证，v0.9.0 的全部遗留项**原样保留**：音频六线、SD 六线、
  电池三线一根都没实测；`Audio` / `Mic` 自检项恒为 WARN，判据仍是耳朵和嘴。
- SD 的 `CARD_NONE` 分支没有实机触发过 —— 它防的是一种没见过的故障形态。

# [0.9.0] - 2026-08-06

实现音频（放音 + 录音）与 SD 卡接口。**本板最后两块空实现被填上，一项未测。**

**级别判定**：MINOR ①（能力宏 `BSP_HAS_AUDIO_OUT` / `BSP_HAS_AUDIO_IN` /
`BSP_HAS_SDCARD` 0→1，接口新增实现，无既有引脚值变动）。

### 新增
- `audio.h` / `audio.cpp`：ES8311 放音 + NS4150B 功放。I2S 全双工（TX|RX）
  单端口安装，`bsp_audio_init/tone/write_mono/set_volume/amp/deinit`。
- `mic.h` / `mic.cpp`：ES7210 双麦录音，`bsp_mic_init/read/peak_level`。
  **必须在 `bsp_audio_init()` 之后调用** —— 两颗芯片共用 MCLK/BCLK/LRCK
  (IO8/9/10)，只能跑在同一个 I2S 端口上，端口的安装归放音侧管。
- `sdcard.h` / `sdcard.cpp`：SD_MMC 4-bit，`bsp_sd_init/size_mb/type/rw_check`。
  `bsp_sd_rw_check()` 写一个小文件再读回**逐字节**比对：`cardSize()` 只证明
  「卡认出来了」，**只有 D0 接通的 1-bit 误接也能报出正确容量**。
- `bsp_audio_chip_id()`：`bsp_audio_init()` 时读 ES8311 的 0xFD/0xFE 并原样保存。
  **只打印不判定** —— 本仓库没有 ES8311 数据手册（SOURCES.md §2），
  「0xFD 应该是多少」没有来源。拿记忆里的期望值去判 PASS，
  就是 §4.7 那个错误的 `[OK]` 换个形式再犯一次。

### 变更
- `selftest.cpp`：新增 `Audio` / `Mic` / `SD` 三项，自检项 8→11。
  `bsp_mic_meter()` 从 `board.cpp` 的空实现改为真实电平条（屏底 y≈200）。
- `board.cpp`：删掉 `bsp_audio_ready/beep_startup/tone`、`bsp_mic_meter` 四个空实现。
  `bsp_led_*` 三个仍是空实现 —— 本板确实没有 RGB 灯。
- `bsp_caps.h`：三个能力宏 0→1，并就地写明「宏是 1 不代表这块板真能出声」。
- `docs/BOARD_MATRIX.md`：五块板的版本/成熟度/能力列全部按 `bsp_caps.h` 重新转录，
  并声明本表没有独立真值。此前该表写着 `lcd_085 v1.1.0/verified`（实际 v0.9.0/draft）、
  `touch_lcd_154 v0.1.0` 且触摸列为 ✅（实际 v0.8.0、`BSP_HAS_TOUCH=0`）。

### 撤回（三处已漂移的文档记载，均无参数值变动）
- `docs/hardware_config.md` 验证总表末行「音频 / SD ｜ 未知 ｜ 引脚未取证，
  能力宏维持 0」。该行与同表上方的音频/SD 两行**直接矛盾**，v0.7.0 引脚入档时
  就该删，实际多活了两个版本。
- `docs/SOURCES.md` §3「已知缺口」中的「音频 I2S 与 SD 卡引脚」。
  v0.7.0 起这十二行就躺在 §3 表里。缺的从来不是引脚**值**，是引脚的**验证**；
  两件事写进同一句话，就会让人以为已经解决。
- `docs/SOURCES.md` §5「无电源锁存、无电池分压 ADC」。这是 v0.1.0 在没拿到
  引脚表时的推断，却写成了肯定句；官方表明写 IO1/IO2/IO3 三样都有。

> 这三条都不是新错误，是**旧记载没有随新事实一起更新**。
> 教训：新事实入档时要**反向去搜旧档案里被它推翻的句子**，
> 否则旧句子会一直活着，而且看起来和真话一模一样。

### 未验证 / 遗留

**本版新增的三套接口，一项都没实机跑过。**

- **音频六线（IO7~IO12）一根都没实测。** 判据是耳朵：自检 `Audio` 项会发一声
  1kHz/300ms，听见才算。
- **自检的 `Audio` / `Mic` 两项恒为 WARN，这是设计而非缺陷。** 它们走 I2C，
  音频数据走 I2S，两组线毫不相干 —— I2S 接错这两项照样全绿。
  实机听到声音后，才允许把它们改成 PASS 并把引脚转 `[OK]`。
- **SD 六线（IO13~IO18）未插卡测过。** 挂载失败报 WARN 不是 FAIL：
  这一层区分不了「没插卡」和「引脚错」。
- ES8311 的 0xFD/0xFE 能读出来，但读出来的数**没有东西可以对照**。
  要真正确认器件身份，得先把数据手册弄进 `docs/SOURCES.md` §1。
- 录音只启用 MIC1+MIC2；ES7210 选到 3 路及以上会自动切 TDM，届时 I2S 侧
  也要改成 TDM 时隙配置，两边必须一致。
- `audio.cpp` / `mic.cpp` 与 `boards/lcd_085/` 下的同名文件高度重复。
  没抽到 `lib/bsp_core/` 是因为那层禁止出现 `BSP_PIN_`（check_layering 规则 2）。
  两块板都实机验证过之后，再考虑做成「引脚由板级传入」的共享模块。
- 上一版的电池遗留项全部仍未验证：分压比 3.0 是猜的、`BAT_EN` 是否真是锁存、
  `bsp_power_off()` 是否有效、充电检测满电时无法证伪。
- 触摸、IMU 仍是空实现；`BSP_HAS_TOUCH` 维持 0。

# [0.8.0] - 2026-08-06

实现电池与电源锁存接口。**电池已接上，本版就是为验证它而发。**

**级别判定**：MINOR ①（能力宏 `BSP_HAS_BATTERY`、`BSP_HAS_PWR_LATCH` 0→1，
接口新增实现，无既有值变动）。

### 变更
- `board.cpp`：实现 `bsp_battery_mv()` / `bsp_battery_level()`（0.1V 迟滞档位，
  与 0.85 同一套曲线）/ `bsp_charge_raw()` / `bsp_power_off()`。
- `board.cpp`：新增 `bsp_battery_adc_mv()` 单独暴露 **ADC 原始读数**。
  分压比是 `[DOC]`，只打换算值的话，「电池真是这个电压」和「分压比猜错了」
  分不开 —— 判读必须能拿 raw 去对万用表量到的电池电压。
- `bsp_pins.h`：新增 `BSP_BAT_ADC_RATIO = 3.0f`，标 `[DOC]`（沿用 0.85，未标定）。
- `selftest.cpp`：新增 `Bat` 项，打印 `raw<原始mV> x3=<换算mV> <档位>% chg<充电脚>`。
  自检项 7→8。
- `bsp_caps.h`：`BSP_HAS_BATTERY`、`BSP_HAS_PWR_LATCH` 0→1。
  draft 阶段能力宏只要求「有外设 + 接口已实现」，实机验证是 verified 的准入条件。

### 未验证 / 遗留（**本版几乎全是待验证项**）
- **分压比 3.0 是猜的。** 需要用万用表量电池实际电压，与自检打印的 `raw` 回算。
- **`BAT_EN` 拉高是否真的是电源锁存，未验证。** 判据是拔掉 USB 后板子是否继续运行。
- **`bsp_power_off()` 未验证。** 判据是电池供电下长按 PWR 2 秒是否断电。
- 电量档位曲线直接抄自 0.85，本板电池容量与放电曲线未知。
- 充电检测 `CHG_STAT`：满电时无法证伪，需放电至 4.0V 以下再插 USB 复测。
- 音频 / SD / IMU 接口仍是空实现，相关能力宏维持 0。

# [0.7.0] - 2026-08-06

官方 wiki 引脚表完整入档。此前四组完全空白的引脚一次补齐。

**级别判定**：MINOR ①（新增引脚定义，无既有值变动）。
全部既有 `[OK]` 项与官方表逐行核对，**无一冲突**。

### 实机结果（COM10，v0.6.0 固件）
```
[PASS] I2C  15 18 40 6B | miss:- flaky:-
```
0x6A 三遍全不中，确认为伪应答；官方板载清单只有一颗 QMI8658，
与 0x6B 单一地址吻合，v0.6.0 的撤回结论得到独立印证。

### 撤回
- **§2 中「wiki 没有文本引脚表」这条关于来源本身的记载。** 该表实际是一张
  48 行完整文本表格。抓取工具的一次失败被写成了「该资料不存在此内容」，
  这比写错一个引脚更严重 —— 污染的是「这份资料能不能用」的判断，
  并把后续取证整体导向了官方示例代码这条更窄的路。见 SOURCES.md §4.8。
- §4.1 撤回 v0.1.0 引脚的**理由**。结论始终成立，但正确的理由是
  「引用了真实来源却写下与它完全无关的数字」，不是「来源不可核对」。

### 新增（全部 `[DOC]`，本板一项未实测）
- 电池：`BSP_PIN_BAT_ADC`(1) / `BSP_PIN_BAT_EN`(2) / `BSP_PIN_CHARGE_STAT`(3)
- 音频：`BSP_PIN_PA_CTRL`(7) / I2S MCLK(8) BCLK(9) LRCK(10) DIN(11) DOUT(12)
- IMU：`BSP_PIN_IMU_INT`(6)
- SD 卡：`BSP_PIN_SD_D2`(13) D3(14) CMD(15) CLK(16) D0(17) D1(18)

### 变更
- `board.cpp`：`bsp_board_init()` **第一句改为拉高 BAT_EN**。官方表 IO2 = BAT_EN，
  与 0.85 板电源锁存同引脚同用途，0.85 上不拉高会在电池供电时立刻断电。
  本板未用电池实测，但顺序按最坏情况排。`bsp_power_off()` 相应实现为拉低。
- `board.cpp`：`bsp_charge_raw()` 改为真实读取 `CHG_STAT`，不再恒返回 false。
- 地址宏改名：`BSP_I2C_ADDR_DEV0/1/2` → `BSP_ES8311_ADDR` / `BSP_ES7210_ADDR` /
  `BSP_QMI8658_ADDR`，`BSP_I2C_ADDR_TOUCH` → `BSP_CST816_ADDR`。
  wiki 已点名器件，不必再用无意义的 DEV 编号。

### 未验证 / 遗留
- **`BAT_EN` 拉高与 `bsp_power_off()` 均未用电池实测。** USB 供电下看不出效果。
- 音频 / SD / IMU / 电池的接口全是空实现，相关能力宏因此全部维持 0 ——
  有引脚不等于有实现。
- 四颗 I2C 器件仍未读 chip-id。wiki 载明 + 地址吻合是两个来源互相印证，
  不是寄存器级证实。
- `BSP_PIN_TP_INT`(GPIO48) 由 `[REF]` 改标 `[DOC]`（官方表来源更准确），仍未验证。
- 电池分压比、背光是否 PWM 可调，wiki 均无记载。

# [0.6.0] - 2026-08-06

撤回一个错误的 `[OK]`。I2C 扫描改为三遍并区分稳定/不稳定。

**级别判定**：MINOR。`BSP_I2C_ADDR_DEV2` 的值由 0x6A 改为 0x6B、`DEV3` 移除，
按 VERSIONING.md §3.1 属 MAJOR ②，但 R5 禁止 draft 板升 MAJOR（连续第三版）。

### 实机结果（COM10，v0.5.0 固件）
```
[WARN] I2C  15 18 40 6B | 4 found, miss:6A
```
三个按键逐个按下全部对上。

### 撤回
- `BSP_I2C_ADDR_DEV2 = 0x6A` 的 `[OK]`。**这是一个错误的 `[OK]`，不是错误的来源** ——
  依据只是 v0.2.0 那一次开机的一次扫描，被直接当成了「实机验证通过」。
  v0.5.0 扫不到它。且与 0x15 的出现呈反相关，成因未查明（伪应答？
  还是触摸就绪后改变了总线状态？），读 chip-id 前无法定论。见 SOURCES.md §4.7。

### 变更
- `selftest.cpp`：I2C 扫描 1 遍→**3 遍**，区分「三遍全中」与「时有时无」，
  后者以 `flaky:XX:n` 单列且计入 WARN。**时有时无比干脆不在更危险** ——
  它会让下一次单次扫描重新把它标成 `[OK]`，错误由此复现。
- `Touch` 项改报 `n/3 次应答`，同样暴露稳定性而不只是有无。
- `BSP_I2C_ADDR_DEV2` 改为 0x6B，`BSP_I2C_ADDR_DEV3` 移除。

### 方法论
`[OK]` 的门槛是「实机验证通过」，不是「实机出现过一次」。
本轮之前，`bsp_pins.h` 里所有 I2C 地址的 `[OK]` 都只有单次扫描支撑。

### 未验证 / 遗留
- 0x6A 反相关现象的成因未查明。
- 五个地址上器件的真实身份仍未证，一个 chip-id 都没读。
- `BSP_PIN_TP_INT`(GPIO48) 仍是 `[REF]`。
- 触摸驱动未实现，`BSP_HAS_TOUCH` 维持 0。
- 音频 I2S / SD 引脚未取证，相关能力宏维持 0。

# [0.5.0] - 2026-08-06

按键全部验证完毕；让 I2C 自检项自带诊断信息。

**级别判定**：MINOR ③（`BSP_PIN_BTN_BOOT` 由 `[REF]` 转 `[OK]`，值未变）。

### 实机结果（COM10，v0.4.0 固件）
三个按键逐个按下，丝印与打印名**全部对上**。I2C 项**仍报 WARN**。

### 变更
- `BSP_PIN_BTN_BOOT` 转 `[OK]`。本板按键全部实机确认。
- `selftest.cpp`：I2C 项改为**打印缺失的地址**（`miss:XX`）。
  v0.3.0 与 v0.4.0 连着两版报 WARN，而消息里只有「几个」没有「哪个」，
  两轮实机判读都没能定位。**判读项不给出诊断信息，就是在要人对着代码猜。**
- `selftest.cpp`：把 `0x15` 从总线期望集合里移出。触摸有独立自检项，
  且释放复位后需要额外时间才应答；并进总线判定会让「总线坏」与
  「触摸没醒」共用一个 WARN —— 那正是 v0.3.0 拆分两项要消除的歧义。
  v0.4.0 把它并回去是设计倒退。

### 未验证 / 遗留
- **I2C WARN 的根因仍未定位。** 已连续两版绕开而未查明：v0.3.0 疑似
  `strstr` 判定失效，v0.4.0 改数值比对后依旧 WARN，说明真正缺的是某个
  期望地址而非匹配方式。本版靠 `miss:` 输出定位，结论见下一版。
- `BSP_PIN_TP_INT`(GPIO48) 仍是 `[REF]`：中断从未被使用或验证。
- 五个 I2C 地址上器件的真实身份仍未证，一个 chip-id 都没读。
- 触摸驱动未实现，`BSP_HAS_TOUCH` 维持 0。
- 音频 I2S / SD 引脚未取证，相关能力宏维持 0。

# [0.4.0] - 2026-08-06

修正 KEY/PWR 键位映射，坐实触摸芯片存在。

**级别判定**：`BSP_PIN_BTN_KEY/PWR` 的**值**改了，这是 VERSIONING.md §3.1 的
MAJOR ②，判例表里点名的那一条（0.85 板同款）。但 `check_status_sync.py` 的 R5
规定 `maturity=draft` 必须 `major==0`，draft 板无法升 MAJOR，只能记为 MINOR。
**这是连续第二个版本撞上同一条规则冲突** —— §3.1 与 R5 二者必须改一个，
否则 draft 阶段的引脚修正永远拿不到它应有的版本号信号。

### 实机结果（COM10，2026-08-06，v0.3.0 固件）
```
[WARN] I2C    18 40 6A 6B (4 found)
[WARN] Touch  0x15 在线, 驱动未实现
```
外加逐个按键判读：**KEY 与 PWR 互换**。

### 撤回
- `BSP_PIN_BTN_KEY` 5→4、`BSP_PIN_BTN_PWR` 4→5。**这是推断错，不是来源错**：
  官方示例 `02_button_example` 只给出 `PIN_INPUT1/2/3 = 0/5/4`，从未说明编号与
  物理键的对应，v0.3.0 的映射是未标注的假设。详见 SOURCES.md §4.6。

### 变更
- `BSP_PIN_TP_RST` 转 `[OK]`：拉高后 0x15 才应答，复位脚身份确认。
- 新增 `BSP_I2C_ADDR_TOUCH` = 0x15，标 `[OK]`（在线属实，是不是 CST816 未证）。
- `selftest.cpp`：I2C 期望地址集改为**逐地址数值比对**。v0.3.0 用 `strstr` 找
  "18"/"40"/"6A"/"6B"，四个明明都在扫描列表里却判成 WARN，**原因未定位** ——
  地址是数，不该用字符串包含去匹配，改掉的同时也消除了子串误匹配的隐患。
- `selftest.cpp`：TP_RST 释放后等待 100ms→300ms。v0.3.0 里全总线扫描漏掉 0x15、
  扫完后单独探反而应答，说明 100ms 不够。
- `Btn` 自检项加注释说明它**结构上查不出按键接反** —— v0.3.0 它报 PASS 而键是反的。

### 未验证 / 遗留
- `BSP_PIN_BTN_BOOT` 仍是 `[REF]`：未逐个按下确认。
- `BSP_PIN_TP_INT`(GPIO48) 仍是 `[REF]`：中断从未被使用或验证。
- 五个 I2C 地址上器件的**真实身份仍未证**，一个 chip-id 都没读。
- 触摸驱动未实现，`BSP_HAS_TOUCH` 维持 0。
- 音频 I2S / SD 引脚未取证，相关能力宏维持 0。
- v0.3.0 的 `strstr` 误判原因未查明，只是绕开了。

# [0.3.0] - 2026-08-06

首次实机验证。屏幕点亮、标定图判读正确，LCD 全套参数转 `[OK]`。

**级别判定**：值一处未改，`[REF]`→`[OK]` 属 VERSIONING.md §3.1 的 **MINOR ③**（可信度提升）。
其中含两处按 §3.1 本应触发 MAJOR 的变更 —— 引脚宏改名、能力宏 1→0 —— 但
`tools/check_status_sync.py` 的 R5 规定 `maturity=draft` 必须 `major==0`，
draft 板无法升 MAJOR。此处按 0.x 惯例由 MINOR 吸收，该规则冲突记入仓库待办。

### 实机结果（COM10，2026-08-06）
```
[PASS] PSRAM  8388623 B (8.0MB)
[PASS] Flash  16.0MB
[PASS] LCD    240x240 off0,0
[WARN] Touch  18 40 6A 6B
[PASS] WiFi   5 APs, RSSI -39
[PASS] Btn    idle B1 K1 P1
```
标定图四色边框贴满四边、白色十字居中、无反色、红绿蓝顺序正确。

### 变更
- `bsp_pins.h`：LCD 全套（引脚 / SPI / 宽高 / 偏移 / INVERT / RGB_ORDER）`[REF]`→`[OK]`。
- `bsp_pins.h`：`BSP_PIN_TP_SDA/SCL` **改名**为 `BSP_PIN_I2C_SDA/SCL`，转 `[OK]`；
  新增 `BSP_I2C_FREQ` 与 `BSP_I2C_ADDR_DEV0..3`（0x18/0x40/0x6A/0x6B），标 `[OK]`。
- `bsp_caps.h`：`BSP_HAS_TOUCH` 1→0（接口未实现且芯片未找到）。
- `selftest.cpp`：I2C 与 Touch 拆成两项（原先混报一个 WARN，分不出总线坏还是触摸不在）；
  扫描前先拉低再拉高 `TP_RST` 并等 100ms，释放可能未解除的复位。自检项 6→7。
- `display.cpp`：字体由 2 倍改回 1 倍。2 倍时 240x240 只剩 15 行，
  末行 `N PASS / M WARN / K FAIL` 被挤出屏幕 —— 那是 EVALUATION.md B2 的判读锚点。

### 未验证 / 遗留
- **CST816 未找到**（0x15 无应答）。本版释放复位后重测，结果见下一版。
- 四个 I2C 地址上器件的**真实身份未证** —— 没读任何 chip-id，`ES8311/ES7210/QMI8658`
  目前只是按官方示例目录做的推断。见 SOURCES.md §4.3。
- 板上确有音频编解码与六轴，但 I2S / SD 引脚一个都没取证，
  `BSP_HAS_AUDIO_OUT/IN`、`BSP_HAS_SDCARD` 维持 0。
- 按键仍是 `[REF]`：空闲为高只证明脚上有上拉，**逐个按下未验证**。
- `BSP_LCD_MEM_W/H` 仍是 `[DOC]`：rotation 0 + offset 0 下没有被真正检验。
- 背光只做开关，是否 PWM 可调未确认。

# [0.2.0] - 2026-08-06

首次实现显示链路。此前板级是纯骨架（所有 BSP 函数体为空），烧录成功但屏幕恒黑。

> **无对应 tag。** 本版是同一工作流内的中间状态：已构建、已烧录 COM10、实机结果
> 完整记录在 v0.3.0 条目里，但未单独提交，因此 `touch_lcd_154/v0.2.0` 这个 tag 不存在。
> 代码从 v0.1.0 直接进入 v0.3.0。

### 变更
- 新增 `display.h` / `display.cpp`：LovyanGFX `Panel_ST7789` 240x240，
  含标定图与 `bsp_ui_*` 的板级实现。
- 新增 `selftest.cpp`：6 项板级自检（PSRAM / Flash / LCD / Touch / WiFi / Btn）。
- `board.cpp`：实现背光开关与按键读取，不再是空壳。
- `bsp_pins.h`：**LCD 引脚整体更正**，并新增触摸与按键引脚。
- `bsp_caps.h`：模组型号按 wiki 更正为 ESP32-S3R8 / 16MB Flash / 8MB PSRAM。
- `platformio.ini`：补 `flash_size=16MB`、`default_16MB.csv`、`qio_opi`、`-DBOARD_HAS_PSRAM`
  （此前沿用 devkitc-1 的 4MB 默认值，PSRAM 未开）。

### 撤回
- v0.1.0 的 LCD 引脚 `SCLK=4 / CS=5 / MOSI=6 / DC=7 / RST=8 / BL=15` 声称来自
  「Wiki section 3」，但该 wiki 小节只有图片、无文本引脚表，来源不成立；
  且 GPIO4/5 在官方示例中是按键。详见 SOURCES.md §4.1。
- v0.1.0 的模组型号 `ESP32-S3-PICO-1-N8R8` 无来源。详见 SOURCES.md §4.2。

### 未验证 / 遗留
- 全部引脚均为 `[REF]`（官方 Arduino 示例），无一项实机验证过。
- 面板 GRAM 偏移、RGB 顺序、`INVERT`、SPI 频率上限均未标定。
- CST816 触摸驱动未实现；从机地址未知。
- 官方示例目录含 i2s_audio / qmi8658 / sd_card 示例，
  与 `bsp_caps.h` 的 AUDIO/SDCARD = 0 不符，引脚未取证故暂不改。

# [0.1.0] - 2026-08-05
- 初步建立骨架 (draft)
