# amoled_206 菜单 UI 重构计划（执行文档）

> **文档性质**：给未来实施者（可能是我自己，也可能是分给别的模型/协作者）的施工图。
> **v2.0 起本文档的焦点是阶段 2**：阶段 0/1 已落地并复核通过（见 §0.1），阶段 2 是当前唯一待排期的工作，§4 阶段 2 一节按可直接执行的粒度重写。
>
> | 项 | 值 |
> |---|---|
> | 版本 | v2.0 |
> | 日期 | 2026-08-12 |
> | 上一版本 | v1.0（2026-08-12，规划 阶段 0-5，见 git 历史） |
> | 规划基线 | `0ed8ee5`（v1.0 撰写时的 HEAD） |
> | **当前基线（阶段 2 从此开始）** | `0fe0197`（fix(amoled_206): move Notepad onto input.text session; land in-progress carousel layout refactor —— 阶段 0/1 落地 commit，已复核，见 §0.1） |
> | 涉及文件 | 主要 [boards/amoled_206/interactive_test.cpp](../interactive_test.cpp)，旁及 [ui_widget.h/.cpp](../ui_widget.h)、[ui_layout.h](../ui_layout.h)（阶段 0/1 新增） |
> | 配套文档 | [docs/VERSIONING.md](../../../docs/VERSIONING.md)、[docs/REFACTOR_PLAN.md](../../../docs/REFACTOR_PLAN.md)（本文档的分阶段/DoD 写法照抄它的体例） |

---

## 0. 结论先行

多轮「改字号、去光晕、修溢出」类的修改效果有限，根源不在审美判断，而在**改动一直发生在错误的层级**。真正卡住体验的是两处结构性缺口，且都有确凿的代码证据（见 §1），不是猜测：

1. **"选中项居中"这个行为在代码里从未存在过**——不是渲染出了 bug，是没写这个逻辑分支。
2. **这块板的代码里已经有两套互不相通的渲染基础设施**：物理演示（重力球、水平仪）用的是验证过的 dirty-rect 局部刷新，菜单页用的是整屏 `fillScreen` + 顺序绘制。截图里的文字重影，符合"整屏刷新在 QSPI 传输过程中被拍到"的撕裂特征，而不是绘制坐标算错。

后续所有阶段都是在**消除这两处不一致**，而不是引入新框架或迁移 LVGL。

### 0.1 阶段 0/1 落地复核结论（commit `0fe0197`）

阶段 0/1 已在 `0fe0197` 落地。复核方式：重新跑 `pio run -e amoled_206`（SUCCESS）、`tools/check_layering.py`（PASS）、`tools/check_status_sync.py`（PASS），并逐行核对 diff，不只是信任 commit message 的自述。

**做对的部分**：
- §1.1 的三处硬编码坐标（Home/Settings 绘制各一处 + 触摸命中一处）已收敛到 [ui_layout.h](../ui_layout.h) 单一真值，`grep -n "slot_x\["` 只剩定义无重复；触摸命中测试改为调用 `home_button_bounds()`/`settings_button_bounds()`，和绘制走同一份坐标函数，不是分开维护两份数字。
- Carousel 焦点项已用 `AmoledButton::set_bounds()` 补间真正移动到画布中心（`kHomeCenterX + (index - focus) * step`），不再是"只变缩放和颜色"——这是最初截图里缺失的行为，现在是真实代码路径。
- `s_home_focus`/`s_settings_focus` 语义、`bsp_app_state_json()` 上报字段未变，红线 2 未被触碰。

**遗留的 3 个问题（本次 v2.0 一并列入阶段 2 的动作项，见 §4 阶段 2 「顺带清理」）**：

1. **CHANGELOG 0.18.0 条目完全没提 carousel/ui_layout.h/AmoledButton 的改动**——[CHANGELOG.md](../CHANGELOG.md) 当前只写了 Notepad 的 `input.text` 会话修复，没提同一个 commit 里落地的居中重排、`ui_layout.h` 新文件、`AmoledButton::set_content/needs_draw` 新增 API。以后想查"居中是哪个版本上的"会查不到。
2. **"未验证/遗留"小节只列了 Notepad 相关的未验证项**，没把 carousel 的居中位置、tween 动画观感、触摸命中区域这些同样没上过实机的改动列进去。commit body 的 `Verified-On` 行写了"no on-device verification this commit"，但 CHANGELOG 正文没跟上，按仓库红线 1 的精神（`[OK]` 类断言必须对应实机证据）这里应该显式写清楚。
3. **commit message 自称"阶段 0/1"，实际还夹带了阶段 4 的两项内容**：`AmoledButton::draw_text()` 背景色跟随混合后 `bg`、SysInfoModal 按 Device/Power/Input/Storage-Audio 分组——这两项在 §4 阶段 4 已改标注为「提前完成」，避免后续对照计划表时漏对账。

---

## 1. 现状证据（结构性问题，均有行号锚点）

> 以下 §1.1/§1.2 描述的是基线 `0ed8ee5` 的状态，作为诊断记录保留——阶段 0/1（`0fe0197`）已解决这两条，行号锚点不再对应当前代码。§1.3/§1.4 仍然成立，是阶段 2 要处理的对象。

### 1.1 Carousel 定位是静态数组，没有"重排"这一步

[draw_home_carousel()](../interactive_test.cpp#L278-L304)：
```cpp
const int slot_x[count] = {34, 92, 150, 208};   // 写死，永不随 focus 变化
...
const uint8_t scale = focused ? 120 : 86;        // 选中只改缩放和颜色
```
[draw_settings_track()](../interactive_test.cpp#L306-L351) 同构，`slot_y[count] = {54, 94, 134, 174, 214}`。

**同一组坐标还在触摸命中测试里重复了一份**（[bsp_interactive_test_step() L1828](../interactive_test.cpp#L1828) 的 `slot_x`、[L1847](../interactive_test.cpp#L1847) 的 `slot_y`）——布局常量三处硬编码、互相不知道对方存在，这是后续任何"调整间距/加一项"都会漏改一处的根源。

### 1.2 已有的补间/脏区基础设施，菜单页完全没用上

[ui_widget.h](../ui_widget.h) 里的 `AmoledButton` 已经具备：
- `set_bounds(x, y, w, h, immediate)` + `_from_x/_from_y/_from_w/_from_h`：**内建位置补间**（tween），正是"选中项平移到中心"需要的机制。
- `_dirty` 标志 + `tick()`/`draw(force)`：只在真正变化时重绘。

但这套东西**只用在 WiFi 输入框**（[render_amoled_ui() L422-429](../interactive_test.cpp#L422-L429)）。Home/Settings 的图标改用 [draw_scaled_icon()](../interactive_test.cpp#L260-L276) 手工像素循环，完全绕开了 `AmoledButton`，也就绕开了它的补间和脏区能力。

物理演示部分则是另一套独立方案：[grav_renderer_flush()](../interactive_test.cpp#L1082)、[level_renderer_flush()](../interactive_test.cpp#L1519) 显式实现了"合并脏矩形→局部重绘"，注释里还对照了 LVGL 的 dirty-flag 思路（[L1002-1008](../interactive_test.cpp#L1002-L1008)）。**证明团队已经知道正确做法、且在本板上验证过可行，只是没有应用到菜单 UI。**

### 1.3 菜单渲染是单个 140 行函数的整屏重绘

[render_amoled_ui()](../interactive_test.cpp#L366-L503) 一个函数用 `if/else if` 串联 9 个页面（BootIntro/Home/Settings/WifiModal/SysInfoModal/TouchTest/RunnerApp/RacingApp/NoteApp），每次触发都是 `gfx->fillScreen(BLACK)`（[L405](../interactive_test.cpp#L405)）+ 顺序绘制。重绘由 `s_need_redraw` 门控（不是每帧都刷，这点没问题），但**触发一次就是整屏**，在 240×296 QSPI 面板上不是原子操作，人眼/相机能看到新旧帧重叠的过渡态——截图里"AM"和"Settings/Hub"叠字就是这个特征。

### 1.4 文件本身的边界问题

`interactive_test.cpp` 1880 行里，菜单 UI（状态机+命中测试+绘制，约 L86-660）只占三分之一，其余是 IMU/重力球/水平仪三个物理演示（L800-1758）。两类代码目前共享同一个 `bsp_interactive_test_step()` 入口和同一批静态状态，**但彼此的渲染模型已经不同**（§1.2）。拆分时要分清楚："菜单 UI 拆分"和"物理演示拆分"是两件独立的事，本计划只处理前者。

---

## 2. 红线（违反即返工）

1. **不整体重写、不引入 LVGL**——参考 Waveshare 官方例程的"统一刷新模型"这个思路，不搬它的框架。手写 Arduino_GFX 风格保留。
2. **不改变 `bsp_*` 契约、BLE 协议、`s_ui_page`/`s_home_focus`/`s_settings_focus` 对外语义**——这些被 `bsp_app_state_json()`（[L144](../interactive_test.cpp#L144)）和 `bsp_text_prompt_state()`（[L149](../interactive_test.cpp#L149)）暴露给 Cardputer BLE 端，改了要同步查 `lib/ecosystem_ble/`、`controllers/cardputer/` 有没有依赖具体数值。
3. **结构调整阶段（§4 阶段 0-1）不得夹带绘制内容变更**——挪函数、抽常量的 commit 里画面像素不应该变化；观感变化必须是独立 commit，方便出问题时二分定位到底是"挪坏了"还是"改坏了"。
4. **不能让已工作的路径回归**：WiFi 文本输入（Cardputer BLE → `input.text`/`input.key`）、Touch 命中、`s_scanning_hw` 的硬件自检重扫路径。这三处目前没有 host 侧测试覆盖，只能靠实机走一遍验证（本仓库没有 PlatformIO Unity 测试，见仓库根 CLAUDE.md）。
5. **烧录验证前先核对板子指纹**——沿用已有教训：只插着一块板不代表就是 amoled_206，避免拿别的板子的"全过"日志冒充验证结果。

---

## 3. 目标架构

```
boards/amoled_206/
├── ui_layout.h            新增：布局常量（唯一真值，替掉 §1.1 的三处硬编码）
├── ui_widget.h/.cpp        既有：AmoledButton，扩展补间用途到 carousel item
├── ui_pages/                新增目录，按页拆分（阶段 2 起）
│   ├── ui_page_home.cpp/.h
│   ├── ui_page_settings.cpp/.h
│   ├── ui_page_wifi_modal.cpp/.h
│   ├── ui_page_sysinfo.cpp/.h
│   └── ui_page_touchtest.cpp/.h
└── interactive_test.cpp    瘦身后只保留：状态机分发、物理演示、boot intro
```

不做的事：不抽象 `UiEvent` 统一输入模型（触摸/按键当前逻辑不复杂，抽象收益低于改动风险），先列为**阶段 5（可选，视后续实际维护痛点决定是否做）**。

---

## 4. 分阶段方案

### 阶段 0 —— 布局常量单一真值化（纯挪动，不改画面）✅ 已完成（`0fe0197`）

**动作**：新建 `ui_layout.h`，把 §1.1 提到的三处 `slot_x`/`slot_y` 以及 status bar 高度（24px）、content area 起始 y（25px）、safe margin、footer 区域等，收成命名常量。三处硬编码全部改为引用同一份常量。

**DoD**：
- `grep -n "slot_x\[" boards/amoled_206/interactive_test.cpp` 只剩一处定义、其余为引用。
- 画面像素级不变（同一份固件截图 diff 应为 0，或人工比对确认无变化）。

**验证方法**：`pio run -e amoled_206` 编译通过；实机跑一遍 Home→Settings→WiFi→Back 全路径，触摸命中不回归（原本能点中的位置依然能点中）。

**提交建议**：`refactor(amoled_206): extract UI layout constants, no visual change`

**实际结果**：`0fe0197` 落地，§0.1 复核通过。

---

### 阶段 1 —— Carousel 用 `AmoledButton` 补间重新定位（这是"选中项居中"的真正修复）✅ 已完成（`0fe0197`）

**动作**：
- Home 页 4 个图标槽位、Settings 页 5 个条目槽位，改为用 `AmoledButton::set_bounds()` 驱动位置，而不是 `draw_scaled_icon()` 直接按静态坐标画。
- 定位算法：以 `s_home_focus`/`s_settings_focus` 为中心重新计算各槽位坐标（居中项固定在画布中心，其余按距离偏移），每次 focus 变化时调用 `set_bounds()`（非 immediate），交给已有的补间机制过渡。
- 复用现有 `Icon` 绘制逻辑，不需要新写图标渲染代码，只是把坐标来源换掉。

**DoD**：
- 上下切换 focus 时，选中图标可观察到平移到中心的过渡（而非原地缩放）。
- `s_home_focus`/`s_settings_focus` 语义、按键映射、BLE 上报字段不变（红线 2）。

**验证方法**：实机录屏对比 Up/Down 切换前后的中心图标位置；确认 `bsp_app_state_json()` 上报值未变。

**提交建议**：`feat(amoled_206): center focused carousel item via AmoledButton tween`

**实际结果**：`0fe0197` 落地，§0.1 复核通过。

---

### 阶段 2 —— 菜单页局部刷新（消除整屏撕裂）+ 按页拆分 + 清理阶段 0/1 遗留问题 【当前阶段，待排期】

这三件事合并成一个阶段做：拆分之后每页的重绘范围本来就要重新审视，分开做等于改两遍同一批代码；而 §0.1 的 3 个遗留问题体量很小，跟着这次改动一起收尾，不值得单独开一轮。

#### 2.0 先处理 §0.1 的 3 个遗留问题（本阶段的第一个 commit，和后面的结构改动分开提）

1. 在 `CHANGELOG.md` 补一条说明 `0fe0197` 里实际包含的 carousel/`ui_layout.h`/`AmoledButton` 改动（可以是给 0.18.0 追加一段，也可以另起 0.18.1——参考 `docs/VERSIONING.md` 判断这类"文档补记"该走哪种版本号处理，本身不改行为不算新 MINOR 的功能变更）。
2. 在同一处「未验证 / 遗留」小节里，把 carousel 居中位置、tween 动画观感、触摸命中区域列为待实机验证项，和 Notepad 那批放在一起，不要漏掉。
3. 把阶段 4 里已经在 `0fe0197` 提前完成的两项（见下方阶段 4 标注）在 CHANGELOG 里也对应写清楚，避免"标 0.18.0 只做了 Notepad"这种误导性印象。

**DoD**：CHANGELOG 0.18.0 条目（或追加的 0.18.1）能让人只看 CHANGELOG 就知道 `0fe0197` 实际改了什么、哪些没上过实机——不需要回去翻 diff 才知道。

**提交建议**：`docs(amoled_206): backfill CHANGELOG for carousel/AmoledButton changes landed in 0.18.0`

#### 2.1 按页拆分

**动作**：把 `render_amoled_ui()` 里 9 个 `if/else if` 分支按 §3 目录拆到 `ui_pages/`，`render_amoled_ui()` 降级为纯 dispatch。拆分前先列出跨页共享的 `static` 变量清单（`s_ui_page`、`s_home_focus`、`s_settings_focus`、`s_menu_palette`、`s_home_buttons[]`/`s_settings_buttons[]` 等），决定哪些提升为非 static（放 header）、哪些通过参数传递——不要用 `extern` 补丁式解决，否则后续维护又会退化成新的隐式耦合。

**DoD**：
- `render_amoled_ui()` 本体不再包含任何页面级绘制代码，只做 `switch`/dispatch。
- `pio run -e amoled_206` 编译产物大小相对 `0fe0197` 无异常膨胀。
- `check_layering.py`、`check_status_sync.py` 通过（新文件仍在 `boards/amoled_206/` 内，理论上不触发跨层规则，但作为习惯性回归检查）。

**验证方法**：编译通过 + 实机走一遍 9 个页面确保功能无回归（尤其 WiFi 文本输入、Touch 命中、HW 重扫、阶段 0/1 刚做完的 carousel 居中）。

**提交建议**：`refactor(amoled_206): split menu pages out of render_amoled_ui`

#### 2.2 局部刷新（消除整屏撕裂）

**现状说明**：`0fe0197` 已经在 `render_amoled_ui()` 里做了一层轻量优化——`content_only` 判断同页切换时跳过 `fillScreen(BLACK)` + `draw_status_bar()` 重绘（见 [render_amoled_ui() 的 `same_page`/`content_only` 分支](../interactive_test.cpp)）。但 `draw_home_carousel()`/`draw_settings_track()` 内部仍然对内容区做无条件 `fillRect(..., BLACK)` 再整体重绘所有按钮，**真正的按控件脏矩形重绘还没做**，这是本节要补的部分。

**动作**：
- 参照 `grav_renderer_flush()`/`level_renderer_flush()` 已验证的"合并脏矩形→局部重绘"模式，把 `draw_home_carousel()`/`draw_settings_track()` 内的内容区 `fillRect` 改成只清空真正变化的槽位矩形（`AmoledButton` 已有 `needs_draw()`，可以用它筛出哪些按钮这一帧要重绘，只对这些按钮的新旧位置并集做清空）。
- 状态栏（`draw_status_bar()`）继续保持独立重绘，不并入内容区的脏矩形。
- 复用 `AmoledButton::draw()` 现有的 `force` 参数语义，不需要新造一套脏矩形结构。

**DoD**：
- 页面切换/焦点切换时不再整屏黑闪，肉眼可见的清空范围只覆盖实际移动/变化的按钮。
- 实机拍照/录屏在同一操作序列下不再出现 §0 描述的文字重影/撕裂。

**验证方法**：实机对同一操作序列录屏，人工确认无重影/撕裂；9 个页面逐一走一遍确保功能无回归。

**提交建议**：`fix(amoled_206): switch menu pages from fullscreen redraw to per-widget dirty-rect`

---

### 阶段 3 —— 状态栏真实数据，低频刷新

**动作**：`draw_status_bar()` 的时间（`10:42 AM`）、电量（`98%`）改为读取真实 RTC / AXP2101（若本板有对应 `bsp_*` 接口，没有则先查 `bsp_caps.h` 的 `BSP_HAS_*` 确认能力是否已实现，不能凭官方例程假设存在）。刷新周期 1-2 秒一次，独立于内容区重绘节奏，避免每次 focus 切换都重读传感器。

**DoD**：状态栏数值随真实时间/电量变化；内容区重绘不触发状态栏重读。

**验证方法**：实机观察数分钟，确认时间走动、电量与已知 USB 供电/电池状态一致。

**提交建议**：`feat(amoled_206): drive status bar from real RTC/battery, low-frequency refresh`

---

### 阶段 4 —— 收尾观感（文本背景、系统信息页分组）⚠️ 已提前完成两项（`0fe0197`，未在 CHANGELOG 里注明，见 §0.1 第 3 点）

**动作**：
- ✅ **已完成**：`AmoledButton::draw_text()` 的背景色跟随当前混合后的 `bg`（而非固定用 `_palette->panel`），消除过渡态的脏边。（`0fe0197` 里 `draw_text()` 新增 `bg` 形参，调用处传入 `mix565()` 混合后的值。）
- ✅ **已完成**：SysInfoModal 按 Device/Power/Input/Storage-Audio 分组展示，而不是当前一列到底的 8 行诊断。（`0fe0197` 里 `SysInfoModal` 分支已改成四组。）

**DoD**：过渡动画期间无可见色块跳变；系统信息页每组 3-4 行 + 底部操作提示。—— 两项 DoD 均已在 `0fe0197` 里满足，但**均未做实机验证**（`0fe0197` 的 Verified-On 只覆盖编译和静态门禁），阶段 2.0 补 CHANGELOG 时一并列为待实机验证项。

**验证方法**：人工目测 + 实机截图存档对比。

**提交建议**：~~`fix(amoled_206): follow blended bg in button text render`~~ / ~~`feat(amoled_206): regroup SysInfoModal into categories`~~ —— 已随 `0fe0197` 一起提交，不再需要单独 commit；本阶段剩余动作：无（阶段 4 实质已清空，保留标题仅作历史记录）。

---

### 阶段 5（可选，暂不排期）—— 统一输入事件模型

把 touch 命中判定和按键分支收敛成 `UiEvent { Back, Enter, Up, Down, Tap(x,y), Text }`，供 Home/Settings/WifiModal 共用。**只有在阶段 2 拆分后发现命中逻辑仍然频繁互相踩坑时才做**——当前触摸命中代码集中在 `bsp_interactive_test_step()` 一处（[L1806-1863](../interactive_test.cpp#L1806-L1863)），复杂度还没到非抽象不可的程度，提前做属于为假设中的未来需求设计。

---

## 5. 风险与已知取舍

| 风险 | 应对 |
|---|---|
| ~~阶段 1 改动 carousel 定位算法，可能与阶段 0 之后遗漏的第三处硬编码打架~~ | 已解决：`0fe0197` 复核确认三处硬编码归零，触摸命中改读 `home_button_bounds()`/`settings_button_bounds()`（见 §0.1） |
| 触摸命中区域和视觉位置分离维护，容易出现"看着选中了实际点不中" | 已在阶段 0/1 落地时遵守：命中判定直接调用绘制用的同一份坐标函数；阶段 2.2 做脏矩形时不得破坏这个约束 |
| 拆文件到 `ui_pages/` 可能与物理演示共享的静态状态（`s_ui_page` 等）产生跨文件可见性问题 | 阶段 2.1 开工前先列出所有跨页共享的 `static` 变量，决定哪些提升为非 static（放 header）、哪些通过参数传递，避免用 `extern` 补丁式解决 |
| 结构性改动（挪文件、抽函数）和观感/行为改动混进同一个 commit，事后难以二分定位 | `0fe0197` 因为并发写同一文件被迫合并了两个不相关改动（Notepad 修复 + carousel 重构），commit message 里坦白说明了原因——这是一次性妥协，阶段 2 起如无同样的并发冲突，必须遵守红线 3，不重复这个模式 |
| 每次落地后 CHANGELOG 未跟上实际改动范围（§0.1 的教训） | 阶段 2.0 先把这笔账补上；之后每个阶段收尾时，CHANGELOG 更新必须和对应 commit 同批提交，不允许"以后再补" |
| 本板 maturity 仍是 draft（现为 v0.18.0），重构风险窗口是"现在最低、verified 后最高" | 支持在近期排期，不必等其他功能收尾 |
| 没有 host 侧测试，每阶段验证依赖人工实机操作 | 每阶段 DoD 明确列出要走的操作序列，减少"验证了但漏了一条路径"的概率；参考仓库记忆里"人眼判读要批量收"的教训，同一阶段的多个验证点应一次性录屏收集，不要来回烧录；`0fe0197` 至今仍无阶段 0/1 的实机验证记录，阶段 2 实机验证时应把这部分也一并补上 |

---

## 6. 整体验收标准

全部阶段完成后，重新走一遍仓库根 `docs/EVALUATION.md` 里适用于 UI 部分的验收项，并确认：
- `powershell tools/verify.ps1` 通过（layering + status-sync + 5 板全量编译）。
- amoled_206 的 selftest 日志（`bsp_selftest_*`）PASS/WARN/FAIL 计数相对基线 `0fe0197` 无退化。
- `boards/amoled_206/CHANGELOG.md` 按 §4 每阶段的提交补充条目，版本号按 `docs/VERSIONING.md` 的 draft 阶段规则递增 MINOR；且每次提交时同步更新，不留 §0.1 那种事后才发现的空档。
- 阶段 0/1/4（`0fe0197`）目前仍缺实机验证记录（carousel 居中/tween、按钮文字背景、SysInfoModal 分组），阶段 2 实机验证时一并补上，不能让这部分永远停留在"编译通过但没人在真板子上看过"的状态。
