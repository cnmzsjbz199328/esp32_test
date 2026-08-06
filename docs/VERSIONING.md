# 版本控制规范

> 适用范围：本仓库全部板级支持包（BSP）、契约层与共享代码。
> 版本：v1.0 ｜ 日期：2026-08-05 ｜ 配套：[REFACTOR_PLAN.md](REFACTOR_PLAN.md)、[EVALUATION.md](EVALUATION.md)

---

## 1. 为什么硬件 BSP 需要一套单独的版本规范

普通软件库的版本号回答一个问题：「升级会不会编译不过 / 行为变了」。

硬件 BSP 要多回答两个问题：

1. **这个版本的参数被验证到什么程度了？** —— `[DOC]` 抄来的和 `[OK]` 实测的，可信度差一个数量级，但代码看起来一模一样。
2. **验证结论是在什么工具链上得出的？** —— `offset_y = 32` 这个结论依赖 LovyanGFX 的 `Panel_GC9107` 初始化表和 `getMadCtl()` 行为。换个版本的库，结论可能失效，而症状是**花屏，不是编译错误**。

所以本规范在标准 semver 之外加了两样东西：**成熟度等级**（§4）和**验证快照**（§5）。

另一个必须处理的现实：**引脚值写错的破坏力，和删掉一个函数是同一量级的。** 删函数会编译失败，立刻发现；引脚写错则编译通过、烧录成功、然后「按了没反应」查三天。0.85 这块板上，官方文档就把 KEY/PWR 写反了。因此 §3 把「引脚值修正」定为 MAJOR —— 这是本规范与普通 semver 最大的分歧点，也是最重要的一条。

---

## 2. 版本化的单位

单仓库内有 **7 个独立演进的版本化单位**，各自有版本号、各自打 tag：

| 单位 | 版本号载体 | tag 前缀 | 当前 |
|---|---|---|---|
| 契约层 `lib/bsp_api/` | `bsp_version.h` 的 `BSP_API_VERSION_*` | `bsp-api/` | 待建 |
| 板：ESP32-S3-LCD-0.85 | `boards/lcd_085/bsp_caps.h` | `lcd_085/` | 待建 |
| 板：ESP32-S3-Touch-LCD-1.54 | `boards/touch_lcd_154/bsp_caps.h` | `touch_lcd_154/` | 待建 |
| 板：ESP32-S3-ePaper-1.54 | `boards/epaper_154/bsp_caps.h` | `epaper_154/` | 待建 |
| 板：ESP32-S3-Touch-AMOLED-2.06 | `boards/amoled_206/bsp_caps.h` | `amoled_206/` | 待建 |
| 板：ESP32-S3-GEEK | `boards/geek/bsp_caps.h` | `geek/` | 待建 |
| 仓库整体发布 | `README.md` 顶部 | `release/` | 待建 |

**共享代码 `lib/bsp_core/` 不单独版本化** —— 它是契约的实现细节，跟随 `bsp-api` 版本。芯片驱动 `lib/es8311/`、`lib/es7210/` 同理，它们由上游 esp-adf 移植而来，在各自 README 记录移植自哪个上游 commit 即可。

### 2.1 版本号的编译期载体

版本号不能只存在于 tag 和 CHANGELOG 里 —— 那样固件跑起来后无法自证身份。每块板的 `bsp_caps.h` 必须声明：

```c
#pragma once

/* ── 板级身份与版本 ──────────────────────────────────
 * 版本语义见 docs/VERSIONING.md §3；改动前先读那一节。
 * 每次改这里，同步更新 boards/lcd_085/CHANGELOG.md 并打 tag。
 */
#define BSP_BOARD_ID            "lcd_085"
#define BSP_BOARD_NAME          "Waveshare ESP32-S3-LCD-0.85"
#define BSP_BOARD_MODULE        "ESP32-S3-PICO-1-N8R8"

#define BSP_BOARD_VER_MAJOR     1
#define BSP_BOARD_VER_MINOR     1
#define BSP_BOARD_VER_PATCH     0

/* 本板实现的契约主版本，与 BSP_API_VERSION_MAJOR 不符会编译失败 */
#define BSP_BOARD_API_MAJOR     1

/* 成熟度，取值见 VERSIONING.md §4：draft / verified / stable */
#define BSP_BOARD_MATURITY      "verified"

/* ── 能力声明 ────────────────────────────────────────
 * 置 1 表示「本板有此外设，且 bsp_* 接口已实现」。
 * 对 verified 及以上成熟度，置 1 还意味着该外设已实机验证通过。
 */
#define BSP_HAS_DISPLAY         1
#define BSP_HAS_BACKLIGHT       1
#define BSP_UI_REALTIME         1
#define BSP_HAS_TOUCH           0
#define BSP_HAS_AUDIO_OUT       1
...
```

自检的第一行必须打印 `bsp_version_string()`，例如：

```
=== lcd_085 v1.1.0 (verified) / api 1.0 / espressif32@6.12.0 / 2026-08-05 ===
```

**这一行让每一份串口日志都成为可追溯的证据。** 没有它，「这份日志是哪个版本跑出来的」只能靠人记，而人记不住。

---

## 3. semver 语义（硬件 BSP 版）

### 3.1 板级版本号 `MAJOR.MINOR.PATCH`

| 级别 | 触发条件 | 为什么 |
|---|---|---|
| **MAJOR** | ① 契约主版本升级 <br> ② **任何已发布引脚号/几何参数/寄存器序列的修正** <br> ③ 已有 `bsp_*` 接口在本板上的语义变化 <br> ④ 能力宏从 1 降为 0 | ②是本规范的核心分歧点：引脚改了，下游代码**编译照过、运行照错**。用户没有任何编译期信号提示他需要复查。必须靠版本号大跳来强制引起注意 |
| **MINOR** | ① 新增外设支持（能力宏 0→1） <br> ② 新增本板专属接口 <br> ③ 可信度提升且**值未变**（`[DOC]`/`[REF]` → `[OK]`） <br> ④ 验证快照更新（工具链升版并重新实机验证通过） | 向后兼容的能力增加。③单列是因为它虽不改值，但改变了「这个参数能不能被信任」，属于对使用者有意义的信息 |
| **PATCH** | ① 注释、文档措辞 <br> ② 内部重构，行为与参数均不变 <br> ③ 修正不影响参数的实现 bug | 使用者无需做任何事 |

#### 具体判例（照着套即可）

| 变更 | 级别 | 说明 |
|---|---|---|
| 发现 `KEY=4/PWR=5`（文档写反），修正 `bsp_pins.h` | **MAJOR** | 典型的②。任何写了 `bsp_button_pressed(BSP_BTN_A)` 的代码行为都变了 |
| `offset_y` 由 1 改为 32 | **MAJOR** | 同上，显示会从花屏变正常 —— 「变好」也是行为变化 |
| SD 引脚由 `[REF]` 改 `[OK]`，值不变 | **MINOR** | ③：可信度提升，无行为变化 |
| 新增 ES7210 录音支持 | **MINOR** | ①：`BSP_HAS_AUDIO_IN` 0→1 |
| 修正 `bsp_audio.h` 里「录音尚未实现」的过时注释 | **PATCH** | ① |
| 把 ES7210 驱动从 `mic.cpp` 拆到 `lib/es7210/` | **PATCH** | ②：纯内部重构 |
| LovyanGFX 由 1.2.7 升到 1.3.0 并重新实机验证通过 | **MINOR** | ④：验证快照更新 |
| 契约新增 `bsp_touch_read()`，本板不实现 | 不变 | 本板无触摸，与本板无关 |

> **重构期特例**：[REFACTOR_PLAN.md](REFACTOR_PLAN.md) §2.3 那 6 处修正中，#1（SD 标记）按 MINOR、#2–#6（文档/注释）按 PATCH。它们随 P2/P3 的版本一起发布，不单独打版本。

#### 3.1.1 draft 期特例：MAJOR 降级为 MINOR（**必读**）

§4 规定 `draft` 板一律停在 `v0.x`，`tools/check_status_sync.py` 的 R5 会强制
`maturity=draft ⇒ major==0`。这与上面的 MAJOR ② 直接冲突：**draft 板做引脚值修正时，
根本没有 MAJOR 可升。**

规则如下：

> **当 `BSP_BOARD_MATURITY == "draft"` 时，本应触发 MAJOR 的变更一律记为 MINOR。**

这不是妥协，是 0.x 语义的应有之义 —— §4 已经写明 draft「不要基于它做任何应用开发」，
既然不存在合法的下游依赖，MAJOR 要保护的对象也就不存在。

但 MAJOR 的**警示作用**必须补回来，否则引脚修正会淹没在普通 MINOR 里。
因此 draft 板的 MINOR 若含降级变更，CHANGELOG 条目**必须**满足：

1. 有独立的 `### 撤回` 段，逐条列出「旧值 → 新值」与撤回理由；
2. 在条目开头的**级别判定**里写明「本应 MAJOR ×，因 draft 降为 MINOR」；
3. 区分**来源错**与**推断错** —— 前者是资料本身有问题，后者是我们在资料之上
   补了未标注的假设。两者的防范手段完全不同，混为一谈就学不到东西。

一旦该板升到 `verified`（`v1.0.0`），本特例立即失效，MAJOR ② 恢复全效。

> 判例：`touch_lcd_154` v0.4.0（KEY/PWR 键位修正）、v0.6.0（撤回 0x6A 地址）
> 均属此类。二者本应是 MAJOR ②，实际记为 MINOR，CHANGELOG 各有 `### 撤回` 段。

### 3.2 契约层版本号 `bsp-api/MAJOR.MINOR`

契约层不用 PATCH（纯头文件，没有「实现 bug」）。

| 级别 | 触发条件 |
|---|---|
| **MAJOR** | 删除接口、改签名、改语义、新增**必须实现**的接口 → **所有板必须同步修改**，否则 `bsp_version.h` 的断言直接编译失败 |
| **MINOR** | 新增可选接口（由能力宏保护，旧板不改也能编过）、新增能力宏 |

契约层升 MAJOR 是一件大事，会波及五块板。设计新接口时优先考虑「能否做成能力宏保护的可选接口」，把 MAJOR 变成 MINOR。

### 3.3 契约升 MAJOR 时的操作顺序

```
1. 在 feature 分支上改 bsp_api/，五块板全部同步适配
2. 五个 env 全部编译通过
3. 有实机的板（当前只有 lcd_085）跑完整实机回归
4. 合入 main，同时打：bsp-api/v2.0.0 + 每块板各自的 MAJOR tag
5. 每块板的 CHANGELOG 都要有一条记录，注明「因契约升级」
```

**禁止**「先改契约合入，各板慢慢跟进」—— 那会让 main 上存在编译不过的 env，破坏「任意 commit 上五个 env 都能编」这个基本保证。

---

## 4. 成熟度等级

版本号回答「变了什么」，成熟度回答「能信到什么程度」。两者正交，都要记录。

| 等级 | 版本号范围 | 准入条件 | 使用建议 |
|---|---|---|---|
| **draft** | `v0.x.y` | 参数主要来自文档/官方示例，标记以 `[DOC]`/`[REF]` 为主。能编译，可能根本跑不起来 | 仅作为移植起点。**不要基于它做任何应用开发** |
| **verified** | `v1.0.0` 起 | ① 所有 `BSP_HAS_* == 1` 的能力都有实机验证记录 <br> ② `bsp_pins.h` 中这些能力涉及的引脚全为 `[OK]` <br> ③ `docs/hardware_config.md` 验证总表无 ❌ <br> ④ 有完整自检日志与照片存档 <br> ⑤ `tools/check_status_sync.py` 通过 | 可以基于它开发。参数可信 |
| **stable** | `v1.x` 且连续 3 个月无 MAJOR | ① 已满足 verified <br> ② 至少两块同型号实物上验证过（排除个体差异） <br> ③ 至少一个真实应用基于它跑通 | 可作为长期依赖 |

### 4.1 关键规则：不允许「假装成熟」

**`v1.0.0` 是一道闸门，不是一个里程碑。** 一块板可以长期停在 `v0.7.3` —— 那是诚实的状态描述，不是失败。

- 没有实物 → 永远停在 `v0.x`，不管代码写得多完整
- 有一项 `BSP_HAS_* == 1` 的能力没验证 → 不能升 `v1.0.0`。要么去验证，要么把该能力宏改回 0
- 成熟度降级是允许的（例如换批次板子发现参数不符），降级必须伴随 MAJOR 版本升级并在 CHANGELOG 醒目标注

> 当前状态参照：ESP32-S3-LCD-0.85 完成 [REFACTOR_PLAN.md](REFACTOR_PLAN.md) P2 后是 `v1.0.0 / verified`；其余四块板在 P5 后是 `v0.1.0 / draft`。

---

## 5. 验证快照

一次实机验证只对特定的工具链组合有效。每块板的 `CHANGELOG.md` 里，每条**涉及验证的**条目必须附带快照：

```markdown
## [1.1.0] - 2026-08-05

### 变更
- 抽出共享自检层，本板专属项保留在 boards/lcd_085/selftest.cpp
- SD 引脚标记 [REF] → [OK]（值未变，实机挂载 SDHC 32GB 成功）

### 验证快照
| 项 | 值 |
|---|---|
| 验证日期 | 2026-08-05 |
| 硬件 | ESP32-S3-LCD-0.85，SKU 33878，含 1000mAh 电池 + 32GB SDHC |
| platform | espressif32@6.12.0 |
| 关键库 | LovyanGFX 1.2.7, FastLED 3.7.8 |
| 自检结果 | 11 PASS / 0 WARN / 0 FAIL |
| 证据 | baseline/selftest_after_p3.log, baseline/lcd_calibration_after_p3.jpg |
| 验证人 | <姓名> |

### 未验证 / 遗留
- 充电检测 GPIO3：需放电至 4.0V 以下再插 USB 复测（满电时无法证伪）
- BLE：与 WiFi 共射频，未单独验证
- 四麦 TDM：当前仅 MIC1+MIC2
```

**「未验证 / 遗留」段落不允许为空** —— 如果真的什么都不缺，写「无」。留空和写「无」的区别在于：前者可能是忘了想，后者是想过了。0.85 现在的 4 项遗留（充电检测、锁存实战、BLE、四麦 TDM）就是这个段落该记录的东西。

---

## 6. Git 工作流

### 6.1 分支

| 分支 | 用途 | 保护 |
|---|---|---|
| `main` | 唯一长期分支。**任意 commit 上五个 env 都必须能编译通过** | 只接受 PR |
| `feat/<board>/<topic>` | 板级功能，如 `feat/epaper_154/gxepd2-init` | — |
| `feat/api/<topic>` | 契约层变更 | 需五板同步适配后才能 PR |
| `fix/<board>/<topic>` | 修复 | — |
| `refactor/multi-board` | 本次重构的集成分支 | 各阶段 PR 进来 |

> 当前仓库主分支是 `master`。**本次重构不顺带改名**（改名会波及 IDE、远端引用），沿用 `master` 即可，本文档中的 `main` 一律理解为 `master`。若将来要改，单独一次操作，不要混在重构里。

### 6.2 提交信息

Conventional Commits，**scope 必须是版本化单位的 ID**：

```
<type>(<scope>): <简述>

<正文：为什么这么改，而不是改了什么>

Verified-On: lcd_085 hw, 2026-08-05, 11 PASS/0 WARN/0 FAIL   ← 涉及实机验证时必填
Refs: docs/REFACTOR_PLAN.md §4.3
```

| type | 用于 |
|---|---|
| `feat` | 新能力、新接口 |
| `fix` | 修复 |
| `refactor` | 行为不变的结构调整（本次重构的主力） |
| `docs` | 文档 |
| `build` | platformio.ini、依赖版本 |
| `chore` | 门禁脚本、工具 |

| scope | 含义 |
|---|---|
| `lcd_085` / `touch_lcd_154` / `epaper_154` / `amoled_206` / `geek` | 具体板 |
| `api` | 契约层 |
| `core` | 共享实现 |
| `drivers` | `lib/es8311`、`lib/es7210` |
| `repo` | 跨单位的仓库级变更 |

示例：

```
refactor(lcd_085): 迁移至 boards/lcd_085/，引脚宏加 BSP_PIN_ 前缀

行为严格不变，仅移动文件与机械改名。前缀的目的是让
tools/check_layering.py 能用 grep 判定分层违规（见 REFACTOR_PLAN §1.3）。

顺带修正 6 处文档与代码的自相矛盾，清单见 REFACTOR_PLAN §2.3，
每处均往「与已验证代码一致」的方向改，未引入任何新值。

Verified-On: lcd_085 hw, 2026-08-05, 11 PASS/0 WARN/0 FAIL
Refs: docs/REFACTOR_PLAN.md §4.3
```

**`Verified-On:` 尾注是硬性要求**：任何声称「实机验证过」的提交都必须有它。没有这一行的 `[OK]` 标记变更，审查时一律打回。

### 6.3 Tag

```
<unit>/v<MAJOR>.<MINOR>.<PATCH>       lcd_085/v1.1.0   bsp-api/v1.0.0
release/v<X.Y.Z>                       仓库整体发布
```

打 tag 时用附注 tag（`-a`），message 里放该版本的 CHANGELOG 条目摘要 + 成熟度：

```bash
git tag -a lcd_085/v1.1.0 -m "lcd_085 v1.1.0 (verified)

抽出共享自检层；SD 引脚 [REF]→[OK]。
验证：2026-08-05, espressif32@6.12.0, 11 PASS/0 WARN/0 FAIL"
```

**tag 与 `bsp_caps.h` 里的版本宏必须一致。** 建议在 `tools/verify.ps1` 里加一条检查：当前 HEAD 若有板级 tag，则 tag 中的版本号须等于该板 `bsp_caps.h` 的三个宏拼出来的版本。

### 6.4 CHANGELOG

每个版本化单位一份，遵循 [Keep a Changelog](https://keepachangelog.com/zh-CN/1.1.0/) 结构，另加本规范 §5 的「验证快照」与「未验证 / 遗留」两段：

```
boards/lcd_085/CHANGELOG.md
boards/touch_lcd_154/CHANGELOG.md
...
lib/bsp_api/CHANGELOG.md
CHANGELOG.md                  ← 仓库级，只记 release/ 的整体发布
```

板级 CHANGELOG 的读者是**「三个月后拿起这块板的你自己」**，所以写「为什么」比写「改了什么」重要。`git log` 已经记录了后者。

---

## 7. 发布检查清单

给某块板打 `v1.0.0`（draft → verified）之前，逐项确认：

- [ ] `bsp_caps.h` 中所有 `BSP_HAS_* == 1` 的能力，在 `docs/hardware_config.md` 验证总表中均为 ✅
- [ ] `bsp_pins.h` 中上述能力涉及的引脚全部为 `[OK]`
- [ ] `tools/check_status_sync.py` 通过
- [ ] `tools/check_layering.py` 通过
- [ ] `pio run -e <id>` 通过
- [ ] 完整自检串口日志存档于 `baseline/`，首行含 `bsp_version_string()`
- [ ] 关键外设有照片证据（显示屏必须有）
- [ ] `CHANGELOG.md` 含验证快照与「未验证 / 遗留」段落
- [ ] `bsp_caps.h` 的 `BSP_BOARD_MATURITY` 已改为 `"verified"`
- [ ] `docs/BOARD_MATRIX.md` 已同步更新
- [ ] tag 版本号与 `bsp_caps.h` 版本宏一致
