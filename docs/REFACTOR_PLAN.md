# 多板级 BSP 重构方案（执行文档）

> **文档性质**：交付给执行者的施工图。每个阶段都给出「具体动作 → 完成标准(DoD) → 验证方法 → 提交与打标签」。
> **执行者无需先读懂全部背景**，按阶段顺序做即可；但 §0 和 §2 的两条红线必须先读。
>
> | 项 | 值 |
> |---|---|
> | 版本 | v1.0 |
> | 日期 | 2026-08-05 |
> | 基线 commit | `20fd930` (Verify SD card and battery on hardware; expose raw charge pin) |
> | 配套文档 | [VERSIONING.md](VERSIONING.md)（版本控制规范，**必读**）、[EVALUATION.md](EVALUATION.md)（验收标准，执行者也应先看一遍） |

---

## 0. 两条红线

这两条违反任意一条，整个交付判定为不合格，不看其他部分（详见 [EVALUATION.md](EVALUATION.md) §5）。

### 红线 1：不得伪造硬件验证状态

`[OK]` 这个标记的含义是**「我把固件烧进这块板子，亲眼看到它工作了」**。它不是「官方文档这么写的」，也不是「代码编译过了」，更不是「看起来应该没问题」。

- 手上没有的板子，所有参数一律标 `[DOC]`，并且**必须写明来源 URL 或官方源码文件路径**。
- 没有实机日志作证据的 `[OK]`，视同伪造。
- 宁可交付一块「全是 `[DOC]` 的诚实骨架」，也不要交付一块「看起来完成度很高但没人验证过的板子」。后者会让下一个人基于错误参数调试三天。

> 为什么这条排第一：本仓库的全部价值在于「这些参数是被证伪过的」。ESP32-S3-LCD-0.85 上已经抓到两处官方文档错误（KEY/PWR 引脚写反、LCD offset 给的是另一套驱动的值）。一旦 `[OK]` 可以随便打，整个仓库退化成又一份不可信的文档。

### 红线 2：ESP32-S3-LCD-0.85 的行为不得回归

这块板是唯一已完成实机验证的板子（11 PASS / 0 WARN / 0 FAIL），它是本次重构的**回归基线**。重构后必须在同一块硬件上跑出同样的结果。

- 重构是**纯结构调整**：移动文件、改名、抽接口。**不允许顺手改任何引脚号、几何参数、寄存器序列、时序值。**
- 确实发现现有代码有 bug，不要在本次重构里修。记录到 `docs/FINDINGS.md`，单独开 issue/分支处理。
- 唯一允许的「值」变更是 §2.3 列出的那 6 处**文档与注释的自相矛盾**，且每一处都只能往「与已验证代码一致」的方向改。

---

## 1. 目标架构

### 1.1 为什么是单仓库多板级，而不是五个仓库

本仓库的真正资产是三样东西，它们**与具体板子无关**，五块板会各要一份：

1. **验证方法论** —— `[OK]/[REF]/[DOC]` 三级可信度标记、像素标尺标定法、「初始化成功 ≠ 通路正常」的电平表验证思路。
2. **自检框架** —— [bsp_selftest.cpp](../lib/bsp/bsp_selftest.cpp) 那 326 行的 PASS/WARN/FAIL 汇报流程、按键监视器、麦克风电平表。
3. **构建避坑知识** —— PSRAM `qio_opi`、8MB 分区表、USB CDC 日志这类「漏配不报错、后期以奇怪症状爆出来」的配置。

拆成五个仓库 = 这三样各复制五份，改一处要改五次，且必然各自漂移（现在一块板内部就已经漂移了，见 §2.3）。

而「每块板参数不同、必须单独测试」这个诉求**不需要靠仓库隔离实现** —— PlatformIO 的 env 天生就是干这个的，`pio run -e amoled_206` 就是纯粹在编那一块板，其余板级目录根本不参与编译。

**退出机制**：将来某块板要做成产品级应用时，`boards/<id>/` 整个目录是自包含的，拷走独立成仓库的成本接近零。反过来（先建五个仓库，跑一半发现要统一）则需要手工 diff 五份已经各自漂移的 BSP。**先合后拆永远优于先拆后合。**

### 1.2 目录结构

```
esp32_test/                          仓库根（目录名不改，避免 IDE/路径大范围失效）
├── platformio.ini                   5 个 env，共享 [common] 基类
├── README.md                        入口：五块板状态一览 + 怎么跑
├── src/
│   └── main.cpp                     ★ 板级无关：只调 bsp_* 契约接口，五块板共用同一份
├── lib/
│   ├── bsp_api/                     ★ 契约层（纯头文件，无实现）
│   │   ├── bsp.h                    统一接口声明
│   │   ├── bsp_types.h              逻辑按键枚举、自检结果类型
│   │   └── bsp_version.h            契约版本 + 编译期版本校验
│   ├── bsp_core/                    ★ 板级无关的共享实现
│   │   ├── selftest.cpp             自检流程骨架（按能力宏裁剪）
│   │   ├── selftest_report.cpp      PASS/WARN/FAIL 汇报与渲染
│   │   └── ui_widgets.cpp           按键监视器、电平条（基于 bsp_ui 抽象）
│   ├── es8311/                      跨板可复用的芯片驱动（已有）
│   └── es7210/                      从 bsp_mic.cpp 抽出（见 §4.3）
├── boards/                          ★ 每块板一个自包含目录
│   ├── lcd_085/
│   │   ├── bsp_caps.h               能力宏 + 板级版本号（编译期真值）
│   │   ├── bsp_pins.h               引脚真值表（全部 BSP_PIN_* 前缀）
│   │   ├── board.cpp                bsp_board_init / 电源 / 按键 / 电池
│   │   ├── display.cpp              面板初始化（LovyanGFX）
│   │   ├── ui.cpp                   bsp_ui_* 在本板上的实现
│   │   ├── audio.cpp  mic.cpp  led.cpp
│   │   ├── CHANGELOG.md             ★ 本板独立变更历史（含验证记录）
│   │   └── docs/
│   │       ├── SOURCES.md           ★ 资料来源档案（读了什么、参数出处、存疑冲突）
│   │       └── hardware_config.md   本板硬件说明与标定过程
│   ├── touch_lcd_154/               骨架
│   ├── epaper_154/                  骨架
│   ├── amoled_206/                  骨架
│   └── geek/                        骨架
├── refs/                            官方资料本地存档（原理图 PDF、Demo 包关键源码摘录）
│   └── <board_id>/                  见 §2.5；大文件不入库时在 SOURCES.md 记明获取途径
├── tools/
│   ├── check_layering.py            门禁：板级符号不得泄漏到 src/ 和 lib/bsp_core/
│   ├── check_status_sync.py         门禁：bsp_pins.h 的 [OK] 标记与文档验证表必须一致
│   └── verify.ps1                   一键跑全部编译期门禁
├── docs/
│   ├── REFACTOR_PLAN.md             本文档
│   ├── VERSIONING.md                版本控制规范
│   ├── EVALUATION.md                验收标准
│   ├── METHOD.md                    ★ 验证方法论（从 0.85 的经验提炼，板级无关）
│   ├── PORTING_GUIDE.md             ★ 如何接入第 6 块板
│   ├── BOARD_MATRIX.md              ★ 五块板能力/验证状态总表
│   └── FINDINGS.md                  重构中发现但不在本次范围内的问题
└── .claude/skills/
    ├── waveshare-bsp-method/        方法论（板级无关，五块板共用）
    ├── esp32-s3-lcd-085/            各板薄壳，只写该板特有的坑
    ├── esp32-s3-touch-lcd-154/
    ├── esp32-s3-epaper-154/
    ├── esp32-s3-amoled-206/
    └── esp32-s3-geek/
```

### 1.3 分层规则（这是整个架构的核心约束）

```
    src/main.cpp          只能 include <bsp.h>
         │
    lib/bsp_core/         只能 include <bsp.h>，不得知道任何板子的存在
         │
   ─────────────────  契约边界（lib/bsp_api/bsp.h）─────────────────
         │
    boards/<id>/          实现契约；可以 include 自己的 bsp_pins.h 和 lib/ 里的芯片驱动
         │
    lib/es8311/ es7210/   纯芯片驱动，引脚/总线由调用方传入，不得 include bsp_pins.h
```

**判定这条规则是否被遵守的机械化方法**：所有引脚宏统一加 `BSP_PIN_` 前缀（§4.2），于是

```bash
grep -rn "BSP_PIN_" src/ lib/bsp_core/ lib/bsp_api/ lib/es8311/ lib/es7210/
# 必须无输出
```

命名规范本身成了门禁条件，这就是为什么值得做这次改名。

### 1.4 五块板的能力矩阵

`boards/<id>/bsp_caps.h` 声明本板有什么。**共享代码用能力宏裁剪，而不是 `#ifdef BOARD_XXX`** —— 前者描述「这块板有什么」，后者描述「这块板不是哪块板」，加第六块板时后者要改遍全仓库。

| 能力宏 | lcd_085 | touch_lcd_154 | epaper_154 | amoled_206 | geek |
|---|:--:|:--:|:--:|:--:|:--:|
| `BSP_HAS_DISPLAY` | 1 | 1 | 1 | 1 | 1 |
| `BSP_HAS_BACKLIGHT` | 1 | 1 | **0** | 1 | 1 |
| `BSP_HAS_TOUCH` | 0 | 1 | 0 | 1 | 0 |
| `BSP_UI_REALTIME` | 1 | 1 | **0** | 1 | 1 |
| `BSP_HAS_AUDIO_OUT` | 1 | ? | ? | ? | 0 |
| `BSP_HAS_AUDIO_IN` | 1 | ? | ? | ? | 0 |
| `BSP_HAS_RGB_LED` | 1 | ? | ? | ? | 0 |
| `BSP_HAS_SDCARD` | 1 | ? | ? | ? | 1 |
| `BSP_HAS_BATTERY` | 1 | ? | ? | ? | **0** |
| `BSP_HAS_PWR_LATCH` | 1 | ? | ? | ? | 0 |
| `BSP_HAS_WIFI` | 1 | 1 | 1 | 1 | 1 |

> 表中 `?` 由执行者按 §2.5 通读资料后填写，并在 `bsp_caps.h` 注释里写明依据（指向该板 `SOURCES.md` 的具体条目）。**填 `?` 是允许的中间态，编造成 1 或 0 不允许。**
>
> `BSP_UI_REALTIME=0` 是墨水屏的关键区分点：刷新一次以秒计，按键监视器/电平表这类实时控件必须整体跳过，而不是「慢一点地跑」。

---

## 2. 前置：基线采集与已知缺陷

### 2.1 采集回归基线（**必须在动任何代码之前做**）

在当前 `20fd930` 上，接好 ESP32-S3-LCD-0.85（含电池、SD 卡），执行：

```powershell
git checkout 20fd930
pio run -e esp32-s3-devkitc-1 -t size   > baseline/size_before.txt
pio run -e esp32-s3-devkitc-1 -t upload
pio device monitor                       # 完整抓取开机到自检结束的全部串口输出
#   → 存为 baseline/selftest_before.log
```

同时用手机拍三张照片存入 `baseline/`：

| 文件 | 内容 | 判读要点 |
|---|---|---|
| `lcd_calibration_before.jpg` | 开机 3 秒的标定图 | 四边最外侧应全红、无雪花 |
| `selftest_screen_before.jpg` | 自检结果屏 | 记录 PASS/WARN/FAIL 计数 |
| `runtime_before.jpg` | 运行态底部状态行 | 电压/电量/充电位 |

**这四份证据是本次重构唯一的正确性判据**，`baseline/` 目录随代码一起提交（加入 git，不要放 .gitignore）。

### 2.2 依赖锁定（先于重构做，否则基线不可复现）

现状有一个隐患：

```ini
platform = espressif32                        ; 浮动，跟随上游更新
lovyan03/LovyanGFX @ ^1.2.0                   ; 浮动，^ 允许 1.x 任意升级
fastled/FastLED @ ^3.7.0                      ; 浮动
```

一个「参数已被实机验证」的仓库，验证结论**只对特定工具链版本成立**。LovyanGFX 若在 1.3 改了 `Panel_GC9107` 的初始化表或 `getMadCtl()` 返回值，`offset_y=32` 这个结论会静默失效 —— 而且症状是花屏，不是编译错误。

先执行：

```powershell
pio pkg list                # 记录当前实际解析到的精确版本
```

把结果写死进 `platformio.ini`：

```ini
platform = espressif32@6.12.0        ; ← 填 pio pkg list 实际输出的版本
lib_deps =
    lovyan03/LovyanGFX @ 1.2.7       ; ← 精确版本，不用 ^
    fastled/FastLED @ 3.7.8
```

> 精确版本号以 `pio pkg list` 的真实输出为准，不要照抄上面的示例数字。

### 2.3 必须在 P2 顺手修掉的自相矛盾（共 6 处）

这些是「单一真值来源」已经漂移的证据，是本次重构**唯一允许的内容性修改**，且每处只能往「与已验证代码/日志一致」的方向改：

| # | 位置 | 现状 | 应改为 | 依据 |
|---|---|---|---|---|
| 1 | `bsp_pins.h` SD 段 6 个引脚 | `[REF]` | `[OK]` | commit `20fd930` + 文档「SDHC 32GB 挂载成功」 |
| 2 | `docs/hardware_config.md` 外设验证总表「按键 ×3」行 | `BOOT(0)/KEY(5)/PWR(4)` | `BOOT(0)/KEY(4)/PWR(5)` | 同文档 §按键 已明确纠正过，此处是漏改 |
| 3 | 同上表 ES8311 行 | 「驱动未实现」 | 「已验证，见 `boards/lcd_085/audio.cpp`」 | commit `cfe1c2d`、`e56f9bc` |
| 4 | 同上表 ES7210 行 | 「驱动未实现」 | 「已验证，MIC1+MIC2」 | commit `cfe1c2d` |
| 5 | `bsp_audio.h` 文件头注释 | 「录音（ES7210）尚未实现」 | 删除该句 | `bsp_mic.cpp` 已存在 |
| 6 | `bsp_pins.h` I2S 段注释 | 「录音：I2S1 **TDM 模式**，4 个 slot」 | 与 `bsp_mic.h` 一致：同一 I2S 端口全双工、MIC1+MIC2 标准 I2S；TDM 为未来扩展 | `bsp_mic.h` 的实现说明与之直接冲突 |

> 第 6 处尤其危险：`bsp_pins.h` 自称「全项目唯一真值来源」，却在描述一个代码里并不存在的实现。下一个人照它写 TDM 配置会直接对不上。

**修完后 `tools/check_status_sync.py`（§4.6）必须能跑通** —— 这个脚本的存在意义就是让第 1、2 类漂移下次无法悄悄发生。

---

## 2.5 资料来源清单与通读要求（P5 的前置，不可跳过）

### 2.5.1 为什么单独立一节

0.85 这块板已经证明了一件事：**Waveshare 的 wiki 页面不足以支撑板级支持包。**

现有 [hardware_config.md](../boards/lcd_085/docs/hardware_config.md) 里最有价值的三个参数 —— `I2S_DIN = 11`、电池分压系数 `×3.0`、电量分档曲线 —— **wiki 页面和 Arduino 示例里都没有**，只存在于官方 ESP-IDF 工程的 `components/esp_bsp/bsp_codec.c` 和 `bsp_power_manager.c`。而 wiki 页面明确写错的地方有两处（KEY/PWR 引脚对调、LCD offset 给的是另一套驱动的值）。

**结论：wiki 页面是可信度最低的来源，不是最高的。** 资料的可信度排序是：

```
原理图 PDF  >  官方 ESP-IDF BSP 源码  >  官方 Arduino 示例  >  wiki 页面
   （电路事实）    （量产代码，含全部参数）   （只演示部分外设）     （人工撰写，会错）
```

所以本节把「通读资料」定为 P5 的强制前置步骤，且要求产出可审查的摘要，而不是「看过了」这种无法验收的状态。

### 2.5.2 五块板的资料入口

| 板 | 官方文档 | 备注 |
|---|---|---|
| ESP32-S3-LCD-0.85 | https://docs.waveshare.net/ESP32-S3-LCD-0.85 | 已完成，作为参照样板 |
| ESP32-S3-Touch-LCD-1.54 | https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.54 | |
| ESP32-S3-ePaper-1.54 | https://docs.waveshare.com/ESP32-S3-ePaper-1.54 | |
| ESP32-S3-Touch-AMOLED-2.06 | https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-2.06 | |
| ESP32-S3-GEEK | https://docs.waveshare.com/ESP32-S3-GEEK | |

> `docs.waveshare.com` 与 `docs.waveshare.net` 是同一 wiki 的国际站/中文站，内容可能有版本差。**两个都看，有出入的地方记进 `SOURCES.md` 的存疑表**。

每块板必须找齐并通读以下 5 类资料（每类的实际 URL/文件名由执行者填进该板的 `SOURCES.md`）：

| # | 资料类型 | 去哪找 | 为什么必须看 |
|---|---|---|---|
| 1 | **原理图 PDF** | wiki 页面的「资源 / Resources」区 | **可信度最高的来源。** 引脚有疑问时以它裁决。至少要能从图上确认：主控模组型号、显示屏接口、电源路径、每个外设的实际连接 |
| 2 | **官方 Demo 压缩包** | wiki 的 Demo 下载链接 | 里面同时含 Arduino 和 ESP-IDF 两套工程 |
| 3 | **ESP-IDF BSP 源码** | Demo 包内 `examples/*/components/esp_bsp/` 之类路径 | **参数最全的来源。** 重点读 `bsp_board.h`、`bsp_display.c`、`bsp_codec.c`、`bsp_power_manager.c`、`bsp_touch.c` |
| 4 | **Arduino 示例** | Demo 包内 | 好读，但只演示部分外设，缺的引脚要回到 #3 找 |
| 5 | **官方 GitHub 仓库（若有）** | 在 https://github.com/waveshareteam 下按板名搜索 | 可能比 Demo 包新；0.85 对应 `waveshareteam/ESP32-S3-LCD-0.85` |

此外按需补充：显示屏驱动 IC 的 datasheet（AMOLED 的 QSPI 时序、墨水屏的刷新波形都必须查芯片手册，wiki 不会写）、触摸 IC datasheet、PMIC datasheet。

### 2.5.3 产出：`boards/<id>/docs/SOURCES.md`

通读的产出物不是「看完了」，而是每块板一份资料档案，**这是 P5 交付的必需文件**：

```markdown
# <板名> 资料来源档案

## 1. 已获取的资料
| # | 类型 | 名称/URL | 获取日期 | 本地路径 | 是否读完 |
|---|---|---|---|---|---|
| 1 | 原理图 | ESP32-S3-GEEK-Schematic.pdf | 2026-08-06 | refs/geek/sch.pdf | 是 |
| 3 | ESP-IDF BSP | Demo/ESP-IDF/.../esp_bsp/bsp_board.h | 2026-08-06 | — | 是 |
...

## 2. 未能获取的资料
| 类型 | 找过哪些地方 | 影响 |
|---|---|---|
| PMIC datasheet | wiki 资源区、厂商官网均无 | 电池相关参数暂时无法确认，BSP_HAS_BATTERY 保持 0 |

## 3. 关键参数来源对照
每个写进 bsp_pins.h 的值，在此登记它取自哪一份资料的哪个位置。
| 参数 | 值 | 来源 | 位置 |
|---|---|---|---|
| BSP_PIN_LCD_SCLK | 39 | ESP-IDF BSP | bsp_display.h:22 |
| BSP_PIN_I2S_DIN | ? | 未找到 | Arduino 示例无此项，ESP-IDF 工程缺 codec 部分 |

## 4. 存疑与冲突（★ 最重要的一节）
资料之间互相矛盾、或与 0.85 经验不符的地方，全部登记在此。
| 项 | A 说 | B 说 | 处理 |
|---|---|---|---|
| 触摸中断脚 | wiki: GPIO16 | 原理图: GPIO15 | 以原理图为准记 [DOC]，标注冲突，待实机裁决 |

## 5. 本板与 0.85 的结构性差异
影响架构的差异（不是引脚差异），例如：电源管理是 PMIC 而非 GPIO 锁存、显示走 QSPI 而非 SPI、无电池等。
这些差异决定 bsp_caps.h 怎么填，以及契约层是否需要扩展。
```

**第 4 节「存疑与冲突」是这份档案的核心价值。** 0.85 上抓到的两处官方文档错误，如果当初有这张表，会在写代码之前就被标出来，而不是烧了四轮固件才发现。发现冲突不是麻烦，**是这一步最有价值的产出** —— 一条都没发现反而值得怀疑是否真的读了。

### 2.5.4 通读的验收方式

「读完了」无法验证，但下面三件事可以：

1. `SOURCES.md` 的第 3 节 —— 每个 `[DOC]` 参数都能指到具体文件的具体位置，抄不出来就是没读
2. `SOURCES.md` 的第 4 节 —— 至少要有内容（`docs.waveshare.com` 与 `.net` 两站之间、wiki 与原理图之间，几乎必然存在出入）
3. `SOURCES.md` 的第 5 节 —— 结构性差异必须与 `bsp_caps.h` 的能力宏、以及 §4.7 的风险表对得上

> **给执行者的提示**：这一步看起来枯燥，但它是全部工作里投入产出比最高的。0.85 花在标定 LCD offset 上的四轮烧录，本质是资料没读透的代价 —— 官方给的 `offset=(2,1)` 是给 `Arduino_GC9107` 驱动的（它 rotation=0 时下发 `MADCTL=0xC8` 做 180° 翻转，偏移从 GRAM 另一端反着数），换成 LovyanGFX 就必须用「正着数」的 `(0,32)`。这个因果关系写在两份资料的交叉处，只读一份永远看不出来。

---

## 3. 阶段划分

每阶段一个 commit（或一组），阶段之间保证 `pio run` 可编译。禁止把 P2 和 P3 混在一个 commit 里 —— 那会让「行为无变化」变得无法审查。

| 阶段 | 内容 | 硬件依赖 | 预估 | 出口 tag |
|---|---|---|---|---|
| P0 | 基线采集 + 依赖锁定 | 需要 0.85 | 0.5d | `baseline/v1` |
| P1 | 建立契约层 `lib/bsp_api/` | 无 | 1d | — |
| P2 | 迁移 0.85 到 `boards/lcd_085/`，行为不变 | 需要 0.85 | 1.5d | `lcd_085/v1.0.0` |
| P3 | 抽出 `bsp_ui` 与 `lib/bsp_core/` 共享自检 | 需要 0.85 | 1.5d | `lcd_085/v1.1.0` |
| P4 | `platformio.ini` 多 env + 门禁脚本 | 无 | 0.5d | `bsp-api/v1.0.0` |
| P5a | **4 块新板资料通读**（§2.5，产出 `SOURCES.md`） | 无 | 1.5d | — |
| P5b | 4 块新板骨架（全 `[DOC]`） | 无 | 1.5d | 各 `<id>/v0.1.0` |
| P6 | 文档体系与 skill 拆分 | 无 | 1d | — |
| P7 | 交付自检（按 EVALUATION 自评一遍） | 需要 0.85 | 0.5d | `release/v1.0.0` |

> 总计约 9.5 人天。**P2 和 P3 必须由能接触到 ESP32-S3-LCD-0.85 实物的人做**；P1/P4/P5a/P5b/P6 纯软件，可并行分配（但 P5a 必须先于 P5b）。若执行者手上没有 0.85 实物，P2/P3 的实机验证需要与硬件持有者约定回归窗口，不得跳过。

---

## 4. 分阶段执行细则

### P1 — 建立契约层

#### 4.1 `lib/bsp_api/bsp_version.h`：把版本约束交给编译器

版本控制不能只靠文档约定，要靠编译器强制。契约层定义自己的版本，每块板声明它实现的是哪个版本，不匹配直接编译失败：

```c
#pragma once

/* 契约版本。规则见 docs/VERSIONING.md §3
 *   MAJOR：删除/改签名/改语义 —— 所有板必须同步修改
 *   MINOR：新增可选接口 —— 旧板不改也能编过
 */
#define BSP_API_VERSION_MAJOR   1
#define BSP_API_VERSION_MINOR   0

#include "bsp_caps.h"   /* 由 -I boards/<id> 提供 */

#if !defined(BSP_BOARD_ID) || !defined(BSP_BOARD_API_MAJOR)
#  error "boards/<id>/bsp_caps.h 缺少 BSP_BOARD_ID / BSP_BOARD_API_MAJOR 声明"
#endif

#if BSP_BOARD_API_MAJOR != BSP_API_VERSION_MAJOR
#  error "板级 BSP 与契约层主版本不匹配，请按 docs/VERSIONING.md §3.3 升级该板"
#endif

/* 供自检打印，让每一份串口日志都能自证来自哪块板的哪个版本 */
const char* bsp_version_string(void);   /* "lcd_085 v1.2.0 / api 1.0 / built 2026-08-05" */
```

`bsp_version_string()` 的输出必须出现在自检的第一行。这样任何一份串口日志都是自识别的证据 —— 这是 §0 红线 1 能被审查的前提。

#### 4.2 `lib/bsp_api/bsp.h`：统一接口

三个关键设计点，执行时不要自行简化：

**(a) 引脚宏全部加 `BSP_PIN_` 前缀。** 机械改名：`BSP_LCD_SCLK` → `BSP_PIN_LCD_SCLK`、`BSP_I2S_MCLK` → `BSP_PIN_I2S_MCLK`、`BSP_BTN_KEY` → `BSP_PIN_BTN_KEY`。**非引脚的参数不加前缀**（`BSP_LCD_W`、`BSP_LCD_OFFSET_Y`、`BSP_I2S_RATE`、`BSP_ES8311_ADDR` 保持原名）。目的见 §1.3：让分层违规可被 grep 检出。

**(b) 按键改用逻辑 ID，不再暴露引脚。** 现在 [main.cpp:70](../src/main.cpp#L70) 直接写 `bsp_button_pressed(BSP_BTN_KEY)`，这让共用 main.cpp 变得不可能（GEEK 的按键完全不同）：

```c
typedef enum {
    BSP_BTN_BOOT = 0,   /* 所有 ESP32 板都有 */
    BSP_BTN_A,          /* 主功能键：0.85 丝印 KEY / GEEK 丝印 KEY0 */
    BSP_BTN_B,
    BSP_BTN_PWR,
    BSP_BTN_COUNT
} bsp_btn_t;

bool        bsp_button_pressed(bsp_btn_t b);  /* 本板没有该键时恒返回 false */
const char* bsp_button_name(bsp_btn_t b);     /* 返回丝印名；没有该键返回 NULL */
```

`bsp_button_name()` 返回 NULL 即表示「本板无此键」，共享的按键监视器据此自动只画存在的键。

**(c) 把 `bsp_display`（面板）和 `bsp_ui`（自检汇报界面）拆成两层。** 这是整个架构里最重要的一个决定，也是墨水屏能被纳入同一体系的唯一办法。

现在自检代码直接用 `lcd.setCursor()` / `TFT_BLACK` —— 这是 LovyanGFX 专属的，墨水屏和 QSPI AMOLED 都套不进去。抽出一层最小汇报界面：

```c
void     bsp_ui_init(void);
void     bsp_ui_clear(void);
void     bsp_ui_printf(const char* fmt, ...);              /* 追加一行，自动滚动 */
void     bsp_ui_status(int line, const char* fmt, ...);    /* 定位行覆盖写 */
void     bsp_ui_bar(int slot, uint16_t value, uint16_t max);
void     bsp_ui_flush(void);       /* 墨水屏在此真正刷屏；LCD 上是空实现 */
uint16_t bsp_ui_cols(void);
uint16_t bsp_ui_rows(void);
```

`lib/bsp_core/` 里的共享自检**只允许调 `bsp_ui_*`，一次也不许碰 `lcd`**。规则：

- 每个自检阶段结束调一次 `bsp_ui_flush()`，中间不刷。LCD 实现里 `flush` 是空函数，零成本；墨水屏实现里它是唯一真正刷屏的地方，于是一屏结果只刷一次而不是每行刷一次。
- `BSP_UI_REALTIME == 0` 的板子上，按键监视器和电平表整体不编译（不是「跑得慢」，是根本不适用）。

保留 `bsp_display_*` 用于该板专属的图形能力（LovyanGFX 的 `lcd` 对象、墨水屏的局刷 API），只是**共享层不许用**。

#### P1 完成标准

- [ ] `lib/bsp_api/` 三个头文件建立，只有声明没有实现
- [ ] `lib/bsp_api/` 里不出现任何具体引脚号
- [ ] 此阶段不改动现有 `lib/bsp/`，仓库仍可编译通过

---

### P2 — 迁移 0.85（行为严格不变）

#### 4.3 文件搬迁映射

| 原位置 | 新位置 | 处理 |
|---|---|---|
| `lib/bsp/bsp_pins.h` | `boards/lcd_085/bsp_pins.h` | 引脚宏加 `BSP_PIN_` 前缀；修 §2.3 的 #1、#6 |
| `lib/bsp/bsp_board.cpp` | `boards/lcd_085/board.cpp` | 加逻辑按键映射表 |
| `lib/bsp/bsp_display.{h,cpp}` | `boards/lcd_085/display.cpp` | `BspLGFX` 类定义移入板级；`lcd` 仍导出 |
| `lib/bsp/bsp_audio.*` | `boards/lcd_085/audio.cpp` | 修 §2.3 的 #5 |
| `lib/bsp/bsp_mic.cpp` | `boards/lcd_085/mic.cpp` + `lib/es7210/` | **拆分，见下** |
| `lib/bsp/bsp_led.*` | `boards/lcd_085/led.cpp` | — |
| `lib/bsp/bsp_selftest.*` | 暂原样搬到 `boards/lcd_085/selftest.cpp` | P3 再拆共享部分 |
| `docs/hardware_config.md` | `boards/lcd_085/docs/hardware_config.md` | 修 §2.3 的 #2/#3/#4 |

**ES7210 驱动拆分**：[bsp_mic.h](../lib/bsp/bsp_mic.h) 说明里写明寄存器序列移植自 esp-adf 的 `es7210.c`。这部分是**纯芯片驱动，与板子无关**，其他板若也用 ES7210 应当复用。按 `lib/es8311/` 的现有形态拆成 `lib/es7210/`：

- 进 `lib/es7210/`：I2C 寄存器读写序列、增益换算、初始化表
- 留 `boards/lcd_085/mic.cpp`：I2S 端口/引脚配置、与 `bsp_audio_init()` 的全双工时序约定、`bsp_mic_peak_level()`

判据：`lib/es7210/` 里不得出现任何 `BSP_PIN_*`，所有引脚和 I2C 实例由调用方传入。

> `bsp_mic.h` 里那段「ES7210 与 ES8311 共用 MCLK/BCLK/LRCK，必须同端口全双工，所以 `bsp_mic_init()` 之前必须先调 `bsp_audio_init()`」的约束是**板级的**（源于这块板的走线），不是芯片的，务必留在 `boards/lcd_085/mic.cpp` 并保留完整注释。

#### 4.4 P2 完成标准与验证

**编译期**：

```powershell
pio run -e lcd_085
python tools/check_layering.py          # 板级符号未泄漏
```

**实机回归（关键，不可跳过）**：烧录后与 §2.1 基线逐项比对：

| 检查项 | 判据 |
|---|---|
| 标定图 | 四边最外侧全红、无雪花，与 `lcd_calibration_before.jpg` 一致 |
| 自检计数 | 仍为 11 PASS / 0 WARN / 0 FAIL |
| 自检逐行 | 与 `selftest_before.log` **逐行比对**，只允许新增版本号行、以及 §2.3 修正引起的文字变化 |
| 提示音 | 三声上行音阶正常出声 |
| 跑灯 | 8 颗逐颗点亮、三原色顺序正确 |
| 按键 | BOOT/KEY/PWR 三键按下均有响应，且 **KEY 在 GPIO4、PWR 在 GPIO5**（这是最容易被改名操作弄反的地方，必须实按确认） |
| 麦克风电平表 | 说话时明显冲高 |
| 长按 PWR 2s | 显示 BYE，USB 供电下显示锁存无效提示 |
| 固件大小 | 与 `size_before.txt` 相比 flash 变化在 ±3% 内 |

产出 `baseline/selftest_after_p2.log` 与对应照片，一并提交。

**只有全部通过，才允许打 `lcd_085/v1.0.0`。**

---

### P3 — 抽出共享自检

把 [bsp_selftest.cpp](../lib/bsp/bsp_selftest.cpp) 326 行按「板级无关 / 板级相关」切开：

| 归属 | 内容 |
|---|---|
| `lib/bsp_core/selftest.cpp` | 流程编排、能力宏裁剪、PASS/WARN/FAIL 计数、PSRAM/Flash/WiFi 检测（这三项对所有 ESP32-S3 板都一样） |
| `lib/bsp_core/selftest_report.cpp` | 结果渲染（只调 `bsp_ui_*`） |
| `lib/bsp_core/ui_widgets.cpp` | 按键监视器、电平条（`#if BSP_UI_REALTIME` 包裹） |
| `boards/lcd_085/selftest.cpp` | 本板专属项：I2C 扫描期望地址 0x18/0x40、SD_MMC 4-bit 挂载、电池 ADC ×3.0 与分档曲线 |

同时把 [src/main.cpp](../src/main.cpp) 改造成板级无关：

- `BSP_BTN_KEY` → `BSP_BTN_A`
- `digitalRead(BSP_CHARGE_STAT)` → `bsp_charge_raw()`（`20fd930` 已经加了这个接口，正好用上）
- `lcd.fillScreen(TFT_BLACK)` / `lcd.setCursor()` → `bsp_ui_*`
- 音频/LED/电池相关段落用 `#if BSP_HAS_*` 包裹

#### P3 完成标准

- [ ] `grep -rn "BSP_PIN_\|lcd\.\|TFT_" src/ lib/bsp_core/` 无输出
- [ ] `src/main.cpp` 只 include `<bsp.h>`
- [ ] 实机回归：与 P2 结果一致（**这一步最容易出回归，必须重跑完整实机清单**）
- [ ] 通过后打 `lcd_085/v1.1.0`

---

### P4 — 多 env 构建与门禁

#### 4.5 `platformio.ini`

```ini
[platformio]
default_envs = lcd_085

; ── 五块板共享的基础配置 ───────────────────────────────────
[common]
platform  = espressif32@6.12.0      ; 精确锁定，理由见 REFACTOR_PLAN §2.2
framework = arduino
monitor_speed = 115200
monitor_filters = esp32_exception_decoder
build_flags =
    -DARDUINO_USB_MODE=1
    -DARDUINO_USB_CDC_ON_BOOT=1     ; 各板若有独立 UART 桥，在板级 env 里覆盖
build_src_filter = +<*>

; ── Waveshare ESP32-S3-LCD-0.85 ──────────────────────────
; 模组 ESP32-S3-PICO-1-N8R8 → 8MB Flash(QIO) + 8MB PSRAM(OPI)
; 下面三项漏配不会报错，只会以 malloc 失败 / 固件装不下 / 串口无输出的形式爆出来
[env:lcd_085]
extends = common
board = esp32-s3-devkitc-1
board_build.flash_mode = qio
board_build.f_flash    = 80000000L
board_build.arduino.memory_type = qio_opi
board_upload.flash_size   = 8MB
board_upload.maximum_size = 8388608
board_build.partitions    = default_8MB.csv
build_src_filter = ${common.build_src_filter} +<../boards/lcd_085/>
build_flags =
    ${common.build_flags}
    -I boards/lcd_085
    -DBOARD_HAS_PSRAM
lib_deps =
    lovyan03/LovyanGFX @ 1.2.7
    fastled/FastLED @ 3.7.8

; ── 其余四块板：结构相同，参数待实机确认 ────────────────────
; ⚠️ board / flash / PSRAM 三项必须查模组实物型号后填写，
;    方法见 PORTING_GUIDE.md §2（esptool flash_id 读 features 行）
[env:touch_lcd_154]
extends = common
...
```

要点：

- **env 名 = 板级目录名**，不再用 `esp32-s3-devkitc-1` 这种「board 型号冒充项目名」的写法。
- `-I boards/<id>` 放在 `build_flags`（env 级），使 `bsp_caps.h` / `bsp_pins.h` 对本 env 的**所有编译单元包括 lib/**可见 —— 这是 `bsp_version.h` 的编译期校验能生效的前提。
- `build_src_filter` 的 `+<../boards/xxx/>` 路径相对 `src_dir`。**只挂当前板目录**，其余四块板的源码根本不进编译，天然零干扰。
- Flash/PSRAM 参数每块板都不同，**必须逐块查模组实物型号**，不能从 0.85 复制。0.85 那三行注释记录的坑，每块板都会重踩一次。

#### 4.6 门禁脚本

**`tools/check_layering.py`** —— 分层规则的机械化检查：

```
规则 1: src/ 和 lib/bsp_core/ 中不得出现 BSP_PIN_
规则 2: src/ 和 lib/bsp_core/ 中不得出现 lcd. / TFT_ / LovyanGFX / GxEPD
规则 3: lib/es8311/ lib/es7210/ 中不得出现 BSP_PIN_ 或 include bsp_pins.h
规则 4: src/main.cpp 的 #include 只允许 <Arduino.h> 和 <bsp.h>
违规输出 文件:行号:内容，退出码非 0
```

**`tools/check_status_sync.py`** —— 防止 §2.3 那类漂移再次发生：

```
对每块板：
  解析 boards/<id>/bsp_pins.h  →  {宏名: [OK]/[REF]/[DOC]}
  解析 boards/<id>/docs/hardware_config.md 的「外设验证总表」→ {外设: 状态}
  检查：
    a) 文档标 ✅ 已验证 的外设，其引脚在 bsp_pins.h 中不得为 [DOC]
    b) bsp_pins.h 标 [OK] 的项，文档验证总表必须有对应条目
    c) bsp_caps.h 中 BSP_HAS_xxx == 1 的能力，必须在验证总表中出现
    d) 每个 [DOC] 项的行内必须带来源标注，且该来源能在
       boards/<id>/docs/SOURCES.md 中找到对应条目（见 §2.5.3 第 3 节）
  不一致则报错退出
```

> 规则 d 把「来源可追溯」从人工抽查变成机械检查。实现上不必做语义匹配，只需校验：
> `[DOC]` 行含非空来源字符串，且该字符串在 `SOURCES.md` 中出现过。这足以挡住「随手写个来源糊弄」。

> 这个脚本是本次重构的**长期价值所在**。没有它，`[OK]/[REF]/[DOC]` 只是一种自律；有了它，漂移会在 CI/提交前直接失败。0.85 一块板做了 12 个 commit 就已经漂了 6 处，五块板靠人盯必然失守。

**`tools/verify.ps1`** —— 一键跑全部编译期门禁：

```powershell
# 1. 五个 env 全部编译通过
foreach ($e in @('lcd_085','touch_lcd_154','epaper_154','amoled_206','geek')) {
    pio run -e $e; if (-not $?) { exit 1 }
}
# 2. 分层门禁
python tools/check_layering.py;     if (-not $?) { exit 1 }
# 3. 状态同步门禁
python tools/check_status_sync.py;  if (-not $?) { exit 1 }
# 4. 交叉污染：编 lcd_085 时不得编到其他板的源文件
pio run -e lcd_085 -v | Select-String "boards/(?!lcd_085)" ; # 应无匹配
```

---

### P5 — 四块新板骨架

**每块板交付的是「能编译通过的诚实骨架」，不是「看起来完成的板级支持」。**

#### 4.7.0 第一步：通读资料（**先做完这一步再写任何代码**）

按本文档 §2.5 逐板执行，产出 `boards/<id>/docs/SOURCES.md`。

顺序不可颠倒 —— 先抄引脚再补来源，等于用「已经写下的值」去反向筛选资料，冲突会被无意识地忽略掉。**四份 `SOURCES.md` 完成前，`bsp_pins.h` 应当是空文件。**

#### 4.7.1 每个 `boards/<id>/` 必须包含

1. **`docs/SOURCES.md`** —— 资料档案，格式见 §2.5.3。**这是其余各项的依据，缺它则本板整体判定未完成**
2. **`bsp_caps.h`** —— 能力宏按资料填写，每一项注释写明取自 `SOURCES.md` 的哪一条；无法确认的填 0 并注明「待实机确认」
3. **`bsp_pins.h`** —— **全部标 `[DOC]`**，每个值后面注明来源（精确到文件名+行号 或 文档章节标题，不接受「官方文档」这种写法）
4. **桩实现** —— 契约里 `BSP_HAS_xxx == 1` 的接口给出基于 `[DOC]` 参数的初步实现；`== 0` 的接口不实现（由能力宏裁剪兜底）
5. **`docs/hardware_config.md`** —— 按 0.85 的结构建骨架，「外设验证总表」全部填「❌ 未测」
6. **`CHANGELOG.md`** —— 首条记录，版本 `v0.1.0`，maturity `draft`
7. **`README` 段落** —— 明确写「本板尚无任何实机验证，所有参数不可信」

#### 4.7.2 四块板的已知风险点

下表是**基于 0.85 经验的预判，不是结论** —— 执行者读完资料后，要在 `SOURCES.md` 第 5 节确认或推翻每一条：

| 板 | 关键差异 | 骨架阶段要做的判断 |
|---|---|---|
| **Touch-LCD-1.54** | 240×240 IPS + 电容触摸（I²C） | 契约需新增 `bsp_touch_read()`；确认触摸芯片型号与中断引脚 |
| **ePaper-1.54** | 墨水屏，无逐帧刷新概念 | **最大的异类**。LovyanGFX 不适用，走 GxEPD2。`BSP_UI_REALTIME=0`、`BSP_HAS_BACKLIGHT=0`。**不要硬把它塞进 `bsp_display_flush()` 的语义里** —— 给它平行的 `bsp_epd_*` 接口，共享的只是 board/power/button/UI 这几层 |
| **Touch-AMOLED-2.06** | QSPI 总线（非 SPI）+ 大概率带 PMIC/RTC/IMU | 电源管理可能是 PMIC 芯片而非 0.85 那种 GPIO 锁存 —— 若如此，`bsp_power_off()` 的实现路径完全不同，`BSP_HAS_PWR_LATCH=0` 另加 `BSP_HAS_PMIC=1` |
| **GEEK** | U 盘形态，无电池无音频 | 最简单，因此是**检验能力宏抽象是否合格的试金石**：如果 GEEK 的骨架需要在共享代码里加 `#ifdef`，说明 §1.4 的能力矩阵划分错了，回头改抽象而不是加 ifdef |

#### P5 完成标准

- [ ] 四份 `boards/<id>/docs/SOURCES.md` 完成，五类资料的获取情况均已登记（含「未能获取」的）
- [ ] 每份 `SOURCES.md` 的第 4 节「存疑与冲突」非空，或写明「已交叉核对 X 份资料，未发现冲突」并列出核对了哪些
- [ ] 每份 `SOURCES.md` 的第 5 节与该板 `bsp_caps.h` 的能力宏一致
- [ ] 五个 env 全部 `pio run` 通过
- [ ] 四块新板的 `bsp_pins.h` 中 `[OK]` 出现次数为 **0**（`grep -c "\[OK\]"` 必须为 0）
- [ ] 每个 `[DOC]` 值都能在 `SOURCES.md` 第 3 节查到来源，精确到文件+行号或文档章节
- [ ] 各板打 `<id>/v0.1.0`

---

### P6 — 文档与 skill 拆分

| 文档 | 内容 | 来源 |
|---|---|---|
| `docs/METHOD.md` | **板级无关的验证方法论**：三级可信度标记的定义与升级条件、像素标尺标定法、「初始化成功 ≠ 通路正常」原则、常见「漏配不报错」类问题的排查顺序 | 从 0.85 的 `hardware_config.md` 提炼 |
| `docs/PORTING_GUIDE.md` | 接入第 6 块板的分步清单 | 由 P5 的实际操作反写 |
| `docs/BOARD_MATRIX.md` | 五块板 × 能力 × 验证状态总表 | §1.4 扩展，附各板当前版本号 |
| `docs/FINDINGS.md` | 重构中发现但超出范围的问题 | 持续记录 |

`.claude/skills/` 同步拆分：把现有 [SKILL.md](../.claude/skills/esp32-s3-lcd-085/SKILL.md) 中「硬性规矩 1/4」和「唯一真值来源」表这类板级无关的内容上提到 `waveshare-bsp-method`，各板 skill 只保留该板特有的坑（0.85 保留 offset/invert/MADCTL 那几条）。

> 注意 skill 里的路径引用要跟着改（`lib/bsp/bsp_pins.h` → `boards/lcd_085/bsp_pins.h`），否则 skill 会指向不存在的文件。

---

### P7 — 交付自检

执行者在提交前**自己按 [EVALUATION.md](EVALUATION.md) 打一遍分**，把结果写进 PR 描述。自评发现的不达标项，要么修，要么在 PR 里明确说明为什么不修 —— 后者是可接受的，隐瞒不是。

交付物清单：

- [ ] 代码（P1–P6 全部阶段）
- [ ] `baseline/` 目录：重构前后的串口日志、照片、固件大小
- [ ] 五份 `boards/<id>/docs/SOURCES.md`（0.85 的可由现有 `hardware_config.md` 反写，重点补第 3、4 节）
- [ ] `refs/` 目录或 `SOURCES.md` 中明确的资料获取途径
- [ ] 各板 `CHANGELOG.md` 与 git tag
- [ ] 按 EVALUATION.md 的自评表
- [ ] `docs/FINDINGS.md`：发现但未处理的问题

---

## 5. 版本控制

**完整规范见 [VERSIONING.md](VERSIONING.md)，执行前必读。** 要点摘录：

- **每块板独立版本号**，在单仓库内各自演进：tag 形如 `lcd_085/v1.1.0`、`geek/v0.1.0`
- **契约层独立版本**：`bsp-api/v1.0.0`，由 `bsp_version.h` 的编译期断言强制
- **硬件 BSP 专属的 semver 语义**：引脚值的修正算 **MAJOR**（因为下游代码会静默跑错，而不是编译失败）—— 这是与普通软件 semver 最大的不同
- **成熟度门槛**：`v1.0.0` 只能授予「所有声明为 1 的能力都已 `[OK]`」的板子；未验证的板停留在 `v0.x`
- **每条 CHANGELOG 条目必须带验证记录**：日期、固件版本、实测结果、工具链版本

---

## 6. 执行者须知

**允许自行决定的**：文件内函数顺序、私有辅助函数的命名与拆分、注释措辞、`check_*.py` 的具体实现方式。

**必须先问再动的**：
- 契约层接口的增删改（`bsp.h` 的签名）
- 任何引脚值、几何参数、寄存器序列的改动
- 分层规则的例外（「这里实在没法不 include bsp_pins.h」）
- 阶段合并（尤其是把 P2 和 P3 合成一个 commit）

**发现方案有问题时**：本文档是施工图不是圣旨。如果执行中发现某个设计行不通（很可能出现在 `bsp_ui` 抽象对墨水屏的适配上），**停下来说明问题，不要默默绕过**。绕过的结果通常是在共享层里加一个 `#ifdef`，而那恰好是本次重构要消灭的东西。
