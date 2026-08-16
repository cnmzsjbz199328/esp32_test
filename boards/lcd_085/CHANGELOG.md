# [0.12.1] - 2026-08-16

修复长按 PWR 键关机在本板完全失效的问题（用户实机复测发现）。

### Level decision

PATCH（修正不影响参数的实现 bug，无 `BSP_HAS_*`/`BSP_CAP_*`/引脚变化）。

### 修复

- `src/main.cpp`：v0.12.0 引入的 `bsp_interactive_test_active()` 恒真 +
  `loop()` 提前 `return` 的组合，使得原本挂在 `#if BSP_UI_REALTIME` 块
  末尾的 PWR 长按关机代码永远执行不到——本板自 v0.12.0 起就没有任何可用
  的关机手段。修复方式是把 PWR 长按检测挪到 `loop()` 最前面、任何
  app/启动器 `return` 之前无条件执行；下方两处重复实现随之删除，现在
  全仓库只有一份 PWR 关机逻辑。
- 这是共享代码修复，非本板专属；`amoled_206`（自它第一次接入交互式
  启动器起就有同一缺陷，只是从未被人长按 PWR 复测过）与新引入启动器的
  `epaper_154` 同批一并修复，各自 CHANGELOG 见对应条目。

### 验证快照

| | |
|---|---|
| 日期 | 2026-08-16 |
| 硬件 | ESP32-S3-LCD-0.85 实物（COM7），USB 供电 |
| 自检结果 | 10 PASS / 1 WARN / 0 FAIL（SD WARN 是本机无卡插入，机械原因，非回归） |
| 证据 | [baseline/selftest_lcd_085.log](../../baseline/selftest_lcd_085.log) |
| 关机验证 | 长按 PWR ~2-3 秒，用户目视确认屏幕出现 "BYE"（USB 供电下预期随后转入 "USB powered: latch off has no effect" 提示，未继续复核该后续画面） |

### 未验证 / 遗留

- 仅确认了 "BYE" 画面出现，未确认 USB 供电下的后续 "latch off has no
  effect" 提示画面，也未在纯电池供电下验证真正断电。
- 既有遗留项（电源锁存电池供电实战、充电检测、四麦 TDM）不因本次修复关闭。

# [0.12.0] - 2026-08-16

移植 `amoled_206` 的「静默自检 + Settings 启动器 + Cardputer BLE 遥控」范式到本板
（`docs/BLE_INPUT_AND_UI_ROADMAP.md` Phase 3），并新增一个演示型小应用
Motion Lights，用 8 颗板载 WS2812B 反映配对控制器的六轴 IMU/陀螺仪数据。

**级别判定**：MINOR①（新增能力 `BSP_CAP_INPUT_REMOTE_IMU` 0→1）+ MINOR②
（新增本板专属接口：`boards/lcd_085/interactive_test.cpp` 的启动器/Settings/
Motion Lights 状态机）。不涉及任何已发布引脚号或几何参数改动，不触发 MAJOR。

### 新增

- `src/main.cpp`：共享的 `BSP_AMOLED_INTERACTIVE_TESTS` 开关改名为
  `BSP_INTERACTIVE_LAUNCHER`（纯改名，amoled_206 行为不变，PATCH 记在
  `boards/amoled_206/CHANGELOG.md` [0.18.5]），让其它板也能复用同一条
  「自检静默→交给启动器接管 loop()」路径。
- `boards/lcd_085/bsp_caps.h`：`BSP_INTERACTIVE_LAUNCHER=1`；
  `BSP_DISPLAY_BOOT_CALIBRATION=0`（Settings 启动器的 Home 页已经承担了
  「开机是否正常」的视觉反馈，原本每次开机前 3 秒的彩色标定图案变成纯粹的
  遗留诊断屏，实测下来读作「一直有个测试界面」，故关闭，开机到自检开始的
  时间从 ~3.9s 降到 ~0.87s）；新增 `BSP_CAP_INPUT_REMOTE_IMU=1`
  （本板没有物理 IMU，这个宏承诺的是「能消费对端转发来的 IMU 采样」，不是
  「有传感器」——语义与本文件其余 `BSP_HAS_*` 不同，行内已加注释澄清）。
- `boards/lcd_085/interactive_test.cpp`（新文件）：
  - **Settings 启动器**：Home（Settings / Motion Lights 两项，BOOT 循环、
    KEY 进入）→ Settings（WiFi / Brightness / Volume / About & HW Diag）。
    About 页读的是真实 `bsp_selftest_count()` 计数，不是 amoled_206 那种
    写死的诊断文案——已知的既有缺口，顺带修正。
  - **WiFi**：`WiFi.scanNetworks()` 异步扫描 + 屏上列表选台，开放网络直连，
    加密网络进密码框。密码框完全建在 `input.key`（`char`/`backspace`）上，
    不走 `input.text`——按 `CLAUDE.md` 的 Remote Controller Boundary
    Constitution，`input.key` 才是默认键盘路径，`input.text` 是自动化/
    粘贴旁路；建在前者上密码才能随敲键逐字实时显示在本板自己屏幕上
    （用户明确要求明码显示，不打码）。连接结果加了 15 秒超时判定——很多
    路由器对密码错误不会立刻返回 `WL_CONNECT_FAILED`，之前会一直卡在
    "Connecting..." 读不出失败。
  - **Motion Lights**：与 Settings 平级的独立小应用。`bsp_remote_imu_event`
    的 `ax` 映射到 8 颗灯里的位置（左倾→靠近 LED0/蓝，右倾→靠近 LED7/红，
    水平→绿），加速度模长 `sqrt(ax²+ay²+az²)` 控制亮度。
  - 六个 `bsp_remote_*`/`bsp_app_state_json`/`bsp_text_prompt_state` 弱符号
    覆盖里，本板实现了 key/volume/imu/app_state/text_prompt 五个（无
    `bsp_remote_text_event`——WiFi 密码已改走 `input.key`，见上）。

### 修复

- WiFi 连接页原本每 ~250ms 轮询一次状态就整页 `fillScreen()` 重绘一次，
  肉眼看是明显的全屏黑闪（用户反馈「界面闪烁比较严重」）。改成只
  `fillRect` 局部刷新状态那一行，其余区域（SSID/密码框/页头页脚）只在真正
  变化时（页面切换）整页重绘一次。

### 验证快照

| | |
|---|---|
| 日期 | 2026-08-16 |
| 硬件 | ESP32-S3-LCD-0.85 实物（COM7） |
| platform | espressif32@7.0.1（arduino core 3.20017） |
| 库 | LovyanGFX 1.2.26 / FastLED 3.10.3 |
| 自检结果 | 10 PASS / 1 WARN / 0 FAIL（SD 挂载失败，同一插槽此前已知的机械原因，非固件回归） |
| 证据 | [baseline/selftest_lcd_085.log](../../baseline/selftest_lcd_085.log)、[baseline/BLE_PROTOCOL_V0_4_LCD_085_REGRESSION_20260816.md](../../baseline/BLE_PROTOCOL_V0_4_LCD_085_REGRESSION_20260816.md) |
| BLE 回归 | `tools/ble_protocol_regression.py --address 10:51:DB:39:7F:61 --expect-type lcd_085` → `PASS`，`input.imu` 从上一轮的 `UNSUPPORTED` 变为 `OK`（符合预期） |

### 未验证 / 遗留

- Motion Lights 的 `IMU_TILT_RANGE`/`IMU_ACCEL_MAX` 两个常量是未经真实
  Cardputer 六轴数据标定的估计值——本次回归工具是纯协议模拟器，没有真实
  倾斜/加速度输入，灯效方向与亮度映射范围需要配对真实控制器现场微调。
  WiFi 扫描列表、密码框逐字显示、连接失败提示这几处 UI 改动已由用户在
  实机上目测确认符合预期，但未截图存档。
- 既有遗留项（电源锁存电池供电实战、充电检测、四麦 TDM）不因本次改动关闭。

# [0.11.1] - 2026-08-11

修复 BLE `config.volume.set` 到板级音量实现之间的 C ABI 桥接。

**级别判定**：PATCH（实现 bug 修复；不改变引脚值、`BSP_HAS_*` 或 v0.4 能力声明）。

### 修复

- `board.cpp` 新增 `bsp_audio_set_volume(uint8_t)` C ABI wrapper，转调既有 `bsp_audio_set_volume(int)`。
- 目的：共享 BLE 层通过 `bsp.h` 的 C 接口设置音量时，不再落到 weak no-op 默认实现。

### 验证

- `pio run -e lcd_085` 通过。

### 未验证 / 遗留

- 本轮只做编译与 ABI 路径修复；未在实机上复听低/中/高三档音量差异。
- 既有遗留项（电源锁存电池供电实战、充电检测、BLE 实机回归、四麦 TDM）不因本次修复关闭。

# [0.11.0] - 2026-08-06

重构后的固件**第一次真的在 0.85 实物上跑起来**。这是 FINDINGS.md §A1「当前最大的
遗留项」—— 从 v0.9.0 降级到 draft 起，本板所有 `[OK]` 靠的都是重构**之前**那版固件的
证据，而重构改过引脚宏名、按键 API 与显示抽象，恰是最容易引入静默错误的三类改动。

**级别判定**：MINOR ④（验证快照更新）。**没有任何引脚值或 `[OK]` 标记变化** ——
本板 45 个常量在本轮之前就全是 `[OK]`，本轮提升的是**板级**结论而非参数级结论
（FINDINGS §C9 那条区分）。串口镜像是新增旁路、LCD 输出逐字不变，不构成
MAJOR ③ 的「接口语义变化」。

### 验证快照

| | |
|---|---|
| 日期 | 2026-08-06 |
| 硬件 | ESP32-S3-LCD-0.85 实物 + 32GB SDHC + 1000mAh 锂电 |
| platform | espressif32@7.0.1（arduino core 3.20017） |
| 库 | LovyanGFX 1.2.26 / FastLED 3.10.3 |
| 自检结果 | **11 PASS / 0 WARN / 0 FAIL** |
| 证据 | [baseline/selftest_lcd_085.log](../../baseline/selftest_lcd_085.log) |
| 固件体积 | 926,469 B (text+data)，基线 927,341 B，**−0.09%** |

EVALUATION.md B1–B8 逐项：B1 编译无错 ✅｜B2 11 PASS ✅｜B3 见下「基线的性质」｜
B4 四边最外侧全红、无雪花 ✅｜B5 见下 ✅｜B6 三声上行音阶 + 对麦电平条起伏 ✅｜
B7 8 颗逐颗点亮 + 长按 PWR 出 BYE ✅｜B8 −0.09%，远在 ±3% 内 ✅。

**「11 PASS / 0 WARN / 0 FAIL」这个数字此前被撤回过**（FINDINGS §B7：原 commit
`c0a7455` 声称过，但该数据从未产生过，当时自检只剩 6 项且计数器整体丢失）。
本轮是它第一次真的被产生出来，日志已入仓。

### 新增

- `display.cpp` 的 `bsp_ui_printf` 补上串口镜像，与 `touch_lcd_154` 同一处理。
  本板的理由比 1.54 板更硬：屏只有 **128x128**，1 倍字号下 21 列 x 16 行，
  自检 11 行里但凡有一行折行，末行 `N PASS / M WARN / K FAIL` 就被顶出屏幕 ——
  而那行正是 EVALUATION.md B2 的判读锚点、B3 逐行 diff 的对照物。
  改之前，本板的 B2/B3 **在物理上无法执行**。
  只镜像 `bsp_ui_printf`：`bsp_ui_status()` 是 500ms 一次的刷新行，镜像它会淹掉日志。

  副作用如实记账：版本号行现在打**两遍**（`main.cpp` 的 `Serial.println` 一次、
  镜像一次）。基线日志里那两行相同不是重启了两次，下次 diff 别当成异常。

### 基线的性质（B3 打个折）

`baseline/selftest_lcd_085.log` 是**本轮新建**的，不是重构前的记录 ——
重构前那份 `selftest_before.log` 从来不存在（FINDINGS §A1 已记）。
所以本轮的 B3「与基线逐行 diff」**没有真正执行**，只是把对照物补上了。
下一轮才谈得上回归比对。**别把这份日志说成「与重构前一致」，它证不到那件事。**

### B5 作废一次后重做

第一次按键采集打出 BOOT → PWR → KEY → PWR → KEY → KEY，与指示的
BOOT → KEY → PWR 对不上，且持有者记不清实际按序 —— **日志分不出「按序不同」
与「KEY/PWR 又反了」，判据不成立，整轮作废**（同 v0.12.0 在 1.54 板上踩过的坑）。

重做时把判据收紧到不可能有歧义：**只按丝印 KEY 一颗，别的都不碰**。
打出 `Btn KEY`，`KEY ↔ GPIO4` 直接确认。`PWR ↔ GPIO5` 由另一个单键动作独立确认：
长按丝印 PWR 出 `BYE`，那条路径只有 `BSP_BTN_PWR` 能走通。
两颗键各由一次单键动作确认，没有靠排除法推。

SD 为 `[PASS] SD 29818 MB`，SD_MMC 4-bit 正常，引脚与代码均未改动。
（本轮前两次采集显示未挂载，是测试中途才插的卡导致的，重新上电后正常。）

### 未验证 / 遗留

- **成熟度仍是 `draft`，未升 `verified`/`v1.0.0`。** 卡在 VERSIONING.md §4 准入条件①：
  `BSP_HAS_PWR_LATCH == 1`，但电池供电下长按 PWR 真正断电**从未实测** ——
  本轮长按只在插着 USB 时做过，那时锁存本来就无效，屏上打的正是
  "USB powered: latch off has no effect"。**这一项不补上，v1.0.0 就是假装成熟**（§4.1）。
- `BSP_BAT_ADC_RATIO = 3.0f` 仍是官方源码值而非本板标定值（SOURCES §4.2）。
  本轮读到 4123~4130mV，落在合理区间，但**这证不到分压比** —— 要消掉它需要
  万用表读端电压回算，本轮没做。
- **充电检测 GPIO3** 仍无法证伪：本轮三次读数均为 `raw1`（满电停充），
  与「引脚根本没工作」表现完全一致。需放电到 4.0V 以下再插 USB 复测。
- **ES7210 TDM 4 声道**未做，当前仅 MIC1+MIC2。
- **BLE** 未单独验证。
- **无照片存档**：B4 标定图与 B7 跑灯均为硬件持有者当场目视判读，仓库里没有照片。
  VERSIONING §4 verified 准入条件④要求「完整自检日志与照片存档」，日志已有、照片没有。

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
