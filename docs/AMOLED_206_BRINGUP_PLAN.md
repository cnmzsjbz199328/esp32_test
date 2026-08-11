# amoled_206 实机点亮方案

> 目标：把 `amoled_206` 从「全表 `[REF]`、零 `[OK]`」推到与 `geek` / `epaper_154` 同级的
> 「基础功能实机验证过」。**不追求一次做到 verified**，本方案只负责基础层：
> 串口活着 → 芯片指纹对上 → I2C 总线通 → 电源可控 → 屏幕点亮。
> 触摸 / IMU / RTC / SD / 音频列为阶段 6，做不做由届时决定。
>
> 立案日期：2026-08-11。方法论遵循 [METHOD.md](METHOD.md)，版本号规则遵循
> [VERSIONING.md](VERSIONING.md)，评估口径遵循 [EVALUATION.md](EVALUATION.md)。

---

## 0. 本板与其它四块板的差别（决定了阶段顺序不同）

其它板拿到实物就能直接烧、直接看串口。本板不行，有三条独有的前置障碍：

**(a) `board.cpp` 整片是空桩，连 `bsp_ui_printf()` 都是 `{}`。**

这不是「UI 还没做」，而是**自检结果打不出来**。`lib/bsp_core/selftest.cpp` 的每一行
`[PASS] xxx` 和末尾那句 `N PASS / M WARN / K FAIL` 都走 `bsp_ui_printf()`。
今天把固件烧进去，串口上只会出现 `Serial.println(bsp_version_string())` 那一行版本号，
然后一片安静 —— 而这个现象与「板子挂了」「串口没抓到」长得**一模一样**。
所以阶段 1 的第一件事不是测硬件，是让串口先能说话。

**(b) 电源在 PMIC 手里，不在 GPIO 手里。**

`SOURCES.md` §154 记：系统电源、RTC/IMU/Touch 供电、电池充放电全部由 AXP2101 统一管理。
后果是：**屏幕不亮有一个其它板没有的原因 —— 那条轨根本没上电。**
而「轨没上电」与「QSPI 引脚错」「复位极性反」「初始化序列不对」在现象上都是「黑屏」。
四个原因挤在同一个症状里，硬拆是拆不动的。所以 PMIC 必须排在 AMOLED 前面单独结案。

**(c) PlatformIO 环境是五块板里唯一没配 flash / PSRAM / 分区表的。**

```ini
[env:amoled_206]
extends = common
board = esp32-s3-devkitc-1
```

没有 `flash_size`、没有 `partitions`、没有 `memory_type`、没有 `-DBOARD_HAS_PSRAM`。
`bsp_caps.h` 声明模组是 **ESP32-S3R8**（8MB PSRAM），但工程里 PSRAM 是关的 ——
`test_psram()` 现在跑必然 `FAIL 0 B`，**而那是配置的锅，不是硬件的锅**。
不先修，阶段 1 就会拿到一个假的失败。

---

## 1. 开工前需要的三件东西

| # | 需要什么 | 为什么阻塞 | 谁来给 |
|---|---|---|---|
| 1 | 实物 + USB 线 + COM 口号 | — | 用户 |
| 2 | **官方 Demo 的 AXP2101 上电代码** | `docs/refs/demo/` 下**只存了 `pin_config.h`**。哪条轨（ALDO/BLDO/DCDC）供给 AMOLED、设多少伏，仓库里一个字都没有。**给 PMIC 写错电压是本方案里唯一可能弄坏硬件的动作。** | 补取证，见 §2 |
| 3 | 是否愿意为「屏幕点亮」判读做一轮人眼批量应答 | 屏幕对不对最终只能用眼睛判，没有电信号判据 | 用户 |

第 2 项是硬前置。**在拿到官方上电序列之前，对 AXP2101 只读不写。**

---

## 2. 阶段 0 — 补取证与修基础设施（不接板子，可立即做）

### 0.1 补取 AXP2101 上电序列（`board-source-harvesting` 规程）

目标仓库：`waveshareteam/ESP32-S3-Touch-AMOLED-2.06`，取其 Arduino 示例中的电源初始化
（通常是 `XPowersLib` 的 `setALDO*/setBLDO*/enableALDO*` 调用序列）。
入 `archive/amoled_206/`、登记 `archive.json`、结论写 `SOURCES.md` 新的一节。

⚠️ **抓不到只能记「未能获取」，不能记「官方没有配电源」**（METHOD §3，仓库栽过这个跟头）。
抓不到的退路：AXP2101 手册（已入仓未判读）里的**上电默认值**，加实测 —— 但那要接万用表，
成本高一档，且只有在示例确实取不到时才走。

### 0.2 顺手读一段 AXP2101 手册

只需要三件事，不必通读：芯片 ID 寄存器地址与期望值、ADC 使能位、VBAT/VBUS 读数寄存器与量纲。
这三样决定阶段 3 能不能写出**期望值已知**的判据。

### 0.3 修 `platformio.ini`

```ini
[env:amoled_206]
extends = common
board = esp32-s3-devkitc-1
board_build.flash_mode = qio
board_build.f_flash    = 80000000L
board_build.arduino.memory_type = qio_opi     ; ESP32-S3R8 = 八线 PSRAM，待 esptool 复核
board_build.psram_type = opi
board_upload.flash_size   = ?MB               ; ← 阶段 1 由 esptool flash_id 定，不猜
board_upload.maximum_size = ?
board_build.partitions    = default_?MB.csv
build_flags =
    ${common.build_flags}
    -I boards/amoled_206
    -I lib/bsp_api
    -DBOARD_HAS_PSRAM
```

flash 容量留空是有意的：wiki 主页打印件里有一个数、esptool 会给另一个数，
**两个数对上了才填**。对不上就是一条结论，不是一个障碍。

### 0.4 实现串口 UI（`board.cpp`）

照 `boards/geek/board.cpp:855` 的写法，把 `bsp_ui_printf()` 接到 `Serial.print()`。
本阶段只做 `printf` / `clear` / `flush`，`bsp_ui_status` / `bsp_ui_bar` 继续留空桩 ——
它们要等屏幕起来。`BSP_UI_REALTIME` 暂维持 1（loop 里只有按键与电池，都不会崩）。

### 0.5 清一处文档漂移（v0.3.0 漏改）

`boards/amoled_206/docs/hardware_config.md` 有两处仍写 `BSP_HAS_TOUCH=1`：
表格下方那段、以及「4 项优先取证关键结论」第 3 条。
v0.3.0 已把该宏撤回为 0，CHANGELOG 记了改 `SOURCES.md` §4.2，**但 hardware_config 只改了表格行**。
这正是记忆里那条「真值来源已漂移」的同一种漂移，顺手关掉。

**阶段 0 出口**：`pio run -e amoled_206` 通过、`tools/verify.ps1` 全绿、
AXP2101 上电序列有一手来源或明确记为「未能获取」。

---

## 3. 阶段 1 — 首次烧录：指纹 + 最小自检

**先验指纹，再烧固件**（记忆：只插着一块板不等于是目标板，跑错固件也会打出「全过」）：

```
esptool --port COMx chip_id     # 期望 ESP32-S3，记下 MAC
esptool --port COMx flash_id    # 期望容量与 §0.3 填的一致
```

MAC 记进本轮日志抬头，此后每一轮日志都核对同一个 MAC。

固件内容：`bsp_selftest_board_specific()` 只调三项通用检测 —— `test_flash()`、
`test_psram()`、`test_wifi()`，加一项 `USB CDC alive`。**一根板级引脚都不碰。**

抓取一律用 `python tools/capture_round.py COMx 90`（本板是 USB-Serial-JTAG，
四个坑的症状全是「0 字节」，记忆里已有配方）。日志落 `baseline/amoled206_s1_*.log`。

**出口判据**：串口出现 4 行 `[PASS]/[WARN]` + 一行 `4 PASS / 0 WARN / 0 FAIL`。
PSRAM 那行必须是 `rwOK`（读写比对），**报出容量不算数**。

**此阶段结束才第一次有资格写 `[OK]`**，且只有 Flash / PSRAM / USB 三行。

---

## 4. 阶段 2 — I2C 总线普查（本板性价比最高的一轮）

一次扫描同时检验 **SDA=15 / SCL=14 两根引脚** 与 **六个器件的存在**：

| 期望地址 | 器件 | 备注 |
|---|---|---|
| `0x34` | AXP2101 PMIC | **必须出现**。它是 PMIC，自身永远带电，不依赖任何轨 |
| `0x38` | FT3168 触摸 | 需先拉高 TP_RST(IO9)；不出现要先怀疑复位，别急着怀疑地址 |
| `0x51` | PCF85063 RTC | 可能依赖 PMIC 轨 |
| `0x6B` | QMI8658 IMU | 可能依赖 PMIC 轨 |
| `0x18` | ES8311 | 可能依赖 PMIC 轨 |
| `0x40/0x41` | ES7210 | 地址由拨码/电阻决定，两个都接受 |

⚠️ **两条判读纪律**：

1. **地址应答 ≠ 芯片身份。** 本仓库已经栽过两次（`touch_lcd_154` 的 `ChipID@0xA7`
   读到 0xB6 却无期望值可比、ES7210 同类）。本轮结论只能写「0x38 上有器件应答」，
   不能写「FT3168 已确认」。`0x38` 的型号来源至今仍只有官方示例一个，手册通篇没印地址。
2. **少了几个不算 FAIL，算 WARN。** 因为 `SOURCES.md` 明确记着 RTC/IMU/Touch 供电走 PMIC ——
   阶段 2 在 PMIC 之前跑，缺席是**预期之内**的。缺席名单本身是阶段 3 的输入：
   PMIC 打开轨之后再扫一遍，**前后差集就是「哪条轨供给谁」的实测答案**，
   这比读手册还硬。

判据：`0x34` 缺席 = FAIL（那说明 I2C 两根线本身不通）；其余缺席 = WARN 并列名单。

---

## 5. 阶段 3 — AXP2101 电源（阻塞项）

分两轮，**只读的一轮先单独结案**。

**3a 只读**：读芯片 ID 寄存器比对手册期望值；使能 ADC；读 VBUS / VBAT / SYS。
判据挑期望值自明的那个：**插着 USB，VBUS 必须在 5V 附近**。
它是这一轮唯一不需要万用表、不需要标定系数就能判对错的数 —— 用答案已知的题去测量测量本身。
VBAT 只记录不判读（电池标定已被用户永久搁置，本板不重开这个坑）。

**3b 写轨**：按 §0.1 取到的官方序列开轨，**逐条对得上来源才写，一个凭空推测的电压都不写**。
开完立刻重跑阶段 2 的扫描 —— 差集就是本方案里最硬的一条实测结论。

**出口**：VBUS 读数合理 + 扫描差集有记录。若 §0.1 取证失败，阶段 3b **就地停住**，
方案在此中断并如实上报，**不猜电压继续往下推**。

---

## 6. 阶段 4 — AMOLED 点亮

前置：阶段 3b 已确认屏幕那条轨是开的。

实现：`Arduino_GFX` 的 `Arduino_ESP32QSPI` + `Arduino_CO5300`（`lib_deps` 加一条）。
引脚全取 `bsp_pins.h`；时钟**写侧 ≤ 50MHz、读侧 ≤ 10MHz**，两个上限差 5 倍，
写超是花屏、读超是「看起来像芯片没响应」。首轮**从 20MHz 起步**，别一上来顶到 50。
分辨率 410x502，`offset_x=22 / offset_y=0`。

判读用**一轮批量人眼应答**，不要一问一答（记忆：严谨性归实验设计，一问一答只是我在当键盘）。
固件按固定节奏放一串图案，用户看完一次性回一串答案：

| 试次 | 画什么 | 答错了说明什么 |
|---|---|---|
| 1 | 全屏纯红 → 纯绿 → 纯蓝 | 颜色错位 = 像素格式 / 位序；全黑 = 轨或复位 |
| 2 | 四角各一个 20px 方块 + 中心十字 | 缺角 = offset 不对；整体平移 = 同上 |
| 3 | 沿四边各一条 2px 边框线 | 某边看不见 = 可视窗口比设的小（`geek` 那条老路） |
| 4 | 顶部横向渐变、左侧纵向渐变 | 方向反 = MADCTL 与 offset 组合不匹配 |
| 5 | 阳性对照（正中粗白条）/ 阴性对照（不画） | **两个对照答错，整批作废** |

阴阳对照是必需项，不是凑数：没有它，「没看见」分不开「画错了」与「没看清」。

**出口**：`BSP_PIN_AMOLED_*` 八个引脚由 `[REF]` 升 `[OK]`，`bsp_display_calibration_pattern()`
不再是空桩，`BSP_HAS_DISPLAY=1` 第一次名副其实。

---

## 7. 阶段 5 — 收尾归档（每个阶段结束都要做一遍的缩小版）

- `bsp_pins.h` 对应行 `[REF]` → `[OK]`，**有日志才改**（METHOD §2 红线）。
- `docs/hardware_config.md` 验证总表回填，抬头写「最近一次实机验证：日期 / COM / MAC」。
- `docs/BOARD_MATRIX.md` 本板「验证状态」列改写。
- `CHANGELOG.md` 每阶段一条，级别按 VERSIONING §3.1.1（draft 板一律 MINOR）。
- `tools/verify.ps1` 全绿；`check_status_sync.py` 的 R6 会挡住「宏=1 但没实现」。
- 日志入 `baseline/`。

---

## 8. 阶段 6 — 可选，本方案不承诺

触摸（FT3168 + 四角按压验映射）、IMU、RTC、SD（**SDMMC 1-bit，不是 SPI**，
CMD1/CLK2/D0=3）、音频（ES8311/ES7210，`lib/` 下已有驱动）。

每一项都要记住 R6 那条：**能力宏 =1 的含义是「有此外设 **且** `bsp_*` 接口已实现」**。
取证到型号不等于有支持 —— 这块板在 v0.3.0 已经为此撤回过一次 `BSP_HAS_TOUCH`。

---

## 9. 风险登记

| 风险 | 后果 | 处置 |
|---|---|---|
| AXP2101 写错电压 | **可能烧屏**，本方案唯一的硬件损坏风险 | §1 前置 2 不满足就不写轨 |
| PWR 键 / SYS_OUT(IO10) 语义未知 | 误触发关机，表现为「板子突然没了」 | 阶段 1-3 完全不碰 IO10 |
| QSPI 顶到 50MHz | 花屏，**无任何编译期或运行期信号** | 20MHz 起步 |
| 串口重开导致静默复位 | 整轮数据悄悄作废且看不出来 | 一律 `capture_round.py` 常驻连接 |
| 插了多块板 | 拿错板的日志当本板证据 | 每轮核对 MAC |
| 官方上电序列取不到 | 方案在 §5 中断 | 如实上报，不猜 |
