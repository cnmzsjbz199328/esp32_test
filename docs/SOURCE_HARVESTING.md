# 板级资料取证规程

> 适用范围：为 `boards/<id>/` 建立或修订 `bsp_pins.h`、`docs/SOURCES.md`、`docs/hardware_config.md`。
> 版本：v1.0 ｜ 日期：2026-08-06 ｜ 配套：[METHOD.md](METHOD.md)、[VERSIONING.md](VERSIONING.md)
> 首个完整样例：`boards/geek/`（v0.2.0），本文所有做法都能在那里看到成品。

本文写给**下一个做这件事的人或模型**。照着做，不要发挥。

---

## 0. 一句话结论

**引脚的真值在原理图里，不在 wiki 正文里。** wiki 正文的作用是告诉你原理图在哪。

`boards/geek` v0.1.0 的 9 个引脚宏里有 4 个是错的，其中一个（`BTN_KEY0=36`）
直接撞上 TF 卡的 SCK。它们的来源全部注为「Wiki Hardware Pinout」——
而六个 wiki 子页面全文抽完后确认，**根本没有这个章节**。
拿到原理图只花了一条 `curl`，直链就挂在 wiki 的 Resources 子页上。

---

## 1. 资料的可信度阶梯

取证时按这个顺序找，**低层不能推翻高层**：

| 层级 | 资料 | 标记 | 说明 |
|---|---|---|---|
| 1 | 实机串口日志 + 照片 | `[OK]` | 唯一能给 `[OK]` 的东西 |
| 2 | **官方原理图 PDF** | `[REF]` | 引脚的一手真值。优先级最高的非实测资料 |
| 3 | 官方示例包里的**板级**代码 | `[REF]` | 与原理图互证；还给出几何/寄存器这类原理图没有的参数 |
| 4 | 外壳丝印图 / 板载编号图 | `[DOC]` | 常常是排针方向、SDA/SCL 归属的**唯一**来源 |
| 5 | wiki 正文与规格表 | `[DOC]` | 器件型号、分辨率可信；引脚多半根本没有 |
| — | **通用入门教程页** | **不可用** | 见 §4.2，这是陷阱不是资料 |

两个独立来源指向同一个值 → 在 `SOURCES.md` §3 的「来源」列写「原理图+示例」，
标记仍是 `[REF]`。**互证不能升级为 `[OK]`，只有实机可以。**

---

## 2. 要用户提供什么

一句话：**每个页面一份 PDF（不是网页存档），一板一个文件夹。**

### 2.1 为什么是 PDF 不是「网页，全部」

两种形式都试过（geek 板两份都做了），实测结论：

| | 网页存档 (.html + _files) | **PDF** |
|---|---|---|
| 图片分辨率 | 原始 | **完全相同**（无损内嵌，可用脚本抽出） |
| 文件个数 | 主文件 + 目录，分开就废 | **单文件** |
| 子页面 URL | 有 | **有**（链接注解，脚本可读） |
| 图文对应关系 | DOM 里飘着，要推断 | **版式锁定，图注紧跟图** |
| 图片文件名 / alt | 有 | 丢失 |

只有最后一行是 PDF 的损失。geek 的「尺寸图文件名写着 C6」这条线索确实只在
网页存档里看得到 —— 但那是意外收获，不值得为它换掉前四行的优势。

> ⚠️ 曾经以为「打印成 PDF 会把图片重新编码压糊」。**实测不成立**：
> Chrome 打印出的 PDF 里图片是原分辨率无损内嵌的，`pypdf` 抽出来与网页存档逐像素相同。

### 2.2 让用户做的事

1. wiki 主页 → 打印 → 另存为 PDF；
2. **左侧导航里该板的每个子页面各来一份**（Resources / Arduino / ESP-IDF / MicroPython /
   Firmware Flashing…）。GEEK 是 6 页。**引脚往往不在主页上**；
3. 文件名保留页面标题，全部放在一个目录里（一板一个文件夹，用板子的产品名命名）。

拿到后第一件事是**入仓**，把原件从下载目录移进 `archive/<board_id>/`：

```bash
python tools/harvest_pdf.py --ingest <board_id> "C:/Users/<你>/Downloads/<产品名>"
```

移动而不是复制，理由见 §5.3。入仓后**先别急着读正文**，先跑 §3.1 ——
链接注解会告诉你还该去下载什么。

---

## 3. 怎么读

依赖：`pypdf`、`Pillow`；栅格化另需 poppler 的 `pdftoppm`（Windows 上已有）。

### 3.1 第一步永远是抽外链

```bash
python tools/harvest_pdf.py <输出目录> "下载目录/*.pdf"
```

脚本会写出每份 PDF 的 `.txt`（正文）、`.json`（清单含 sha256）、原分辨率图片，
并**把指向 .pdf/.zip 的直链单独打印出来**。GEEK 这一步直接吐出：

```
⇒ 一手资料直链 (p1): https://files.waveshare.com/wiki/ESP32-S3-GEEK/ESP32-S3-GEEK-Schematic1.pdf
⇒ 一手资料直链 (p1): https://files.waveshare.com/wiki/ESP32-S3-GEEK/ESP32-S3-GEEK-Demo.zip
```

**把这两样下下来。** 原理图是第 2 层资料，示例包是第 3 层，正文只是第 5 层。
在此之前 `SOURCES.md` 里它们一直记在「未能获取」——没人去点那个链接而已。

### 3.2 原理图：用坐标配对，不要用阅读顺序

```bash
python tools/harvest_pdf.py --pairs <schematic.pdf>
```

`extract_text()` 会把原理图上并排的「LCD_CLK」和「GPIO12」拆成相隔很远的两个片段，
**顺序完全不可信**。`--pairs` 用 `visitor_text` 取每个片段的页面坐标，
只认同一 y 基线、且 x 距离不超过半页的配对：

```
LCD_CS       GPIO10     dx=42.1
LCD_CLK      GPIO12     dx=42.1
LCD_MOSI     GPIO11     dx=42.1
```

同一块里 `dx` 应当是常数（这里 42.1），出现异常值就是跨块误配。

**脚本会明确报告它配不出来的项**，例如 GEEK 上的 `LCD_DC` ——
旋转文本在 `pypdf` 里坐标退化成 (0,0)，被主动丢弃了。
这类项**必须人眼确认**，见 §3.4。宁可漏报也不猜。

### 3.3 图里的字要专门去读

Waveshare 的引脚信息**经常整节都是一张图**。GEEK 主页的 "Interface Description"
一节，正文抽出来是空的，实际内容是一张 600×255 的外壳丝印图，
上面写着 `TX 43 / RX 44`、`GP13 GP14 GP6`、`SDA 16 / SCL 17` ——
**这是这三组排针在全部资料里的唯一来源**。

所以：`harvest_pdf.py` 抽出的每一张图都要看，不能只读 `.txt`。

### 3.4 读不清就栅格化放大

```bash
python tools/harvest_pdf.py --crop <pdf> <out.png> <x0> <y0> <x1> <y1> [page] [dpi] [zoom]
```

坐标用 `--pairs` 打印的那套 PDF 点（原点左下角）。GEEK 的 `LCD_DC` 就是这样确认的：

```bash
python tools/harvest_pdf.py --crop schematic.pdf lcd_dc.png 520 108 660 126
```

对内嵌位图（丝印图那类），放大 5 倍用 LANCZOS 足够读清 600px 图上的两位数字。

### 3.5 交叉核对，然后才写值

写进 `bsp_pins.h` 之前，每个值至少问一遍：

- 原理图和示例代码说的是不是同一个数？（GEEK 的 LCD 与 SD 两组各自三处吻合）
- 这个 GPIO 有没有在别处**已经被占用**？
  GEEK 的 `BTN_KEY0=36` 就是撞上了 `SD_SCK=36`，一个 grep 就能查出来。
- 板载资源清单里到底有没有这个器件？
  GEEK 只有一个 BOOT 键，凭空多出来的 `KEY0` 本身就该引起怀疑。

---

## 4. 已知陷阱（每一条都真实发生过）

### 4.1 抓取失败 ≠ 资料不存在

`touch_lcd_154` 上，抓取工具的一次失败被写成「wiki 没有引脚表」并据此撤回了引用，
而那实际是一张 48 行的完整表格。

> **规则：抓取失败只能记入 `SOURCES.md` §2「未能获取」，
> 永远不能升格为关于资料内容的否定判断。**

污染一个引脚只是错一个参数；污染「这份资料能不能用」的判断，会把后续取证整体导向错误的方向。
同理，「主页没有引脚表」也**不能**推出「wiki 没有引脚表」——GEEK 的引脚在原理图里，
而原理图的链接就在子页面上。

### 4.2 通用教程页用的是**别的板**的引脚

GEEK 的 Arduino 教程页开头写着：

> "This tutorial uses the ESP32-S3-Zero as a reference example,
> and all hardware code is based on its pinout."

该页正文里的 `GPIO6` 等值属于 ESP32-S3-Zero，与 GEEK 无关。
**这类页面一个引脚值都不要取。** 板级代码只认官方示例包（`*-Demo.zip`）里的，
因为那才是按本板画的。

拿到任何教程页，**先搜 "reference example" / "based on its pinout" / "以…为例"**。

### 4.3 名字对不上物理归属

原理图 H1 排针那侧只写 `GPIO16` / `GPIO17`，**没写谁是 SDA**。
「SDA=16」这个信息只有外壳丝印图有。这类项标 `[DOC]` 并在注释里写清楚
「原理图仅示 H1 接 GPIO16」——不要假装原理图说过它没说的话。

### 4.4 一脚两用

GEEK 的 GPIO13 既是排针第 1 脚，又是 ESP32-S3 Arduino FSPI 的默认 MISO，
而官方示例调的是无参 `SPI.begin()`。这种冲突不会报错，只会表现为串扰。
**发现即就地在 `bsp_pins.h` 注释里写死**，不要只写在文档里。

### 4.5 缺参数就缺着，不要编

GEEK 的官方示例没有显式设置 SPI 频率，用的是 Arduino 默认值。
因此本仓库**不定义** `BSP_LCD_SPI_FREQ`，并把它写进「已知缺口」。
从别的板抄一个 40MHz 过来，是在制造一个看起来有来源的假值。

---

## 5. 归档规则

分两层：**入库的判读产物**，和**不入库但可重建的原件仓**。

### 5.1 入库：`boards/<id>/docs/refs/`

```
refs/
  <Board>-Schematic*.pdf     ← 原理图原件，必须入库（一般 <1MB）
  archive.json               ← 原件仓的清单，见 §5.2
  demo/                      ← 示例包里**实际引用过**的少数几个源文件
  img/                       ← 判读用过的图：丝印图、板载编号图、原理图裁剪块
  wiki-text/                 ← 每个 wiki 页面的正文抽取（01-main.txt …）
```

原理图入库是例外中的例外：它小、是一手真值、而且 `tools/check_status_sync.py` 的 R3
要求 `SOURCES.md` 里引用的文件必须真实存在。

> `boards/*/docs/` 已在 `platformio.ini` 里被 `build_src_filter` 排除。
> 不加这一条的话，归档进去的示例 `.cpp` 会被 PlatformIO 当成板级源码编译，直接构建失败。

### 5.2 不入库：`archive/<id>/` 原件仓

wiki 页面 PDF 原件（GEEK 6 页共 16.3 MB）与完整示例包（13.9 MB）放这里。
`archive/` 在 `.gitignore` 里。仓库 `.git` 只有 1.6 MB，五块板各塞 30 MB
会让它膨胀两个数量级，而换来的信息量为零 —— 判读结论已经在 §5.1 里了。

**原件仓的价值是「结论存疑时能回到原文再看一眼」**，所以它必须留着，
但不必人人都有一份。

> ⚠️ 不被跟踪的文件夹有个真实风险：**它会悄无声息地消失。**
> GEEK 的 wiki 主页 PDF 就是这么没的 —— 用户整理下载目录时清掉了，
> 而那一页恰好是丝印图的来源。所以清单必须是**被跟踪**的，
> 否则这个文件夹就从「随时能复查」退化成「我这台机器上碰巧还有」。

清单 `boards/<id>/docs/refs/archive.json` 随代码入库，记每份原件的
文件名、字节数、sha256、来源 URL 和一句用途说明：

```bash
python tools/harvest_pdf.py --ingest <board> <下载目录>  # 把原件**移进**原件仓并刷新清单
python tools/harvest_pdf.py --manifest <board>   # 扫原件仓成清单（保留已填的 url/note/kind）
python tools/harvest_pdf.py --verify   <board>   # 校验本地原件与清单是否一致
python tools/harvest_pdf.py --fetch    <board>   # 按 url 重下缺失项
```

### 5.3 入仓一律用 `--ingest`，**移动而不是复制**

同一份资料在两处存在，就又是一个会漂的真值来源 —— 哪天谁改了、删了其中一份，
没有任何机制能发现。所以下载目录在归档后必须是空的，`--ingest` 会自己把它删掉。

`--ingest` 做的事，每一件都是手工复制会漏掉的：

- **按内容判重**，与文件名无关。已经归档过的（哪怕改过名）直接删源文件，不留第二份；
- 规范文件名为 `wiki-NN-<标题>.pdf`，主页面固定排 `01`；
  原理图、示例包等按 `schematic|demo|datasheet|.zip` 识别，**保持原名**；
- 移动后重新算一遍 sha256 校验，不静默；
- 同名不同容时**两份都保留并报告**，绝不覆盖；
- 最后自动刷新清单。

> 用 `--ingest` 时会遇到「同一页有两份不同打印」的情况（ePaper 的主页面就有
> 2.73MB 和 1.53MB 两份）。工具不替你择一，它把两份都收下、编成不同序号，
> 并要求你在清单的 `note` 里写明差异。**体积差很多的，通常是其中一份缺图** ——
> 而图里往往正是引脚信息，见 §3.3。

每条目的 `kind` 决定它能不能自动重建：

| kind | 含义 | 丢了怎么办 |
|---|---|---|
| `download` | 官方服务器上的文件（原理图、示例包） | `--fetch` 自动重下，sha256 应当一致 |
| `print` | 浏览器打印出来的 wiki 页面 | **只能人工重新打印**，且 sha256 一定不同 —— 打印不是确定性过程 |

文件丢失时**不要从清单里删掉那一条**，`--manifest` 会自动把它标成 `"missing": true` 并保留。
`--verify` 对已标记的丢失项不算失败，但对**未标记就消失**的项报 FAIL ——
这两者的区别是「知道它没了」和「不知道它没了」。

---

## 6. 每块板的收尾清单

- [ ] `harvest_pdf.py` 跑过全部页面，外链里的原理图与示例包都已下载
- [ ] `bsp_pins.h` 每个宏都有 `[OK]/[REF]/[DOC]` 与来源短语
- [ ] `SOURCES.md` §1 每行的「本地路径」真实存在；§2 只写「没拿到什么」，不写「它没有什么」
- [ ] `SOURCES.md` §3 的「位置」列与 `bsp_pins.h` 行内注释**逐字一致**
- [ ] §4 记下所有存疑、冲突、撤回；撤回同时在 `CHANGELOG.md` 开 `### 撤回` 段
- [ ] 改过引脚值 → 版本按 [VERSIONING.md](VERSIONING.md) §3.1.1 走（draft 板记 MINOR）
- [ ] `bsp_caps.h` 版本宏、`CHANGELOG.md`、`docs/BOARD_MATRIX.md` 三处同步
- [ ] `python tools/check_status_sync.py` 与 `check_layering.py` 通过
- [ ] `pio run -e lcd_085 -e touch_lcd_154 -e epaper_154 -e amoled_206 -e geek` 五个环境全过
- [ ] 没有实物 → 一个 `[OK]` 都不许写，成熟度停在 `draft`

---

## 7. 当前工作队列（2026-08-06）

`geek` 已完成，是可对照的成品。剩下三块**资料已入仓**，等人做。
一块板做一个分支、一次提交、一个版本号，不要合并成一次。

**原件已经在 `archive/<board_id>/` 里了**，下载目录已清空。
每块板的 `docs/refs/archive.json` 已生成但 **`url` / `kind` / `note` 三列还是空的** ——
填这三列是各板取证任务的一部分，不是可选项：没有 url，原件丢了就重建不了
（`geek` 的 wiki 主页 PDF 已经这么丢过一次）。

各板起手都是同一条：

```bash
python tools/harvest_pdf.py archive/<board_id>/extracted archive/<board_id>/*.pdf
```

先看它打印出来的「一手资料直链」，把原理图和示例包下下来放进 `archive/<board_id>/`，
再 `--manifest` 刷新清单。

### 7.1 `epaper_154` —— 优先做这块

现状：`v0.1.0 / draft`，`bsp_pins.h` **只有 7 个宏**，`hardware_config.md` 只有「未测」两字。
已入仓 7 份 PDF（`archive/epaper_154/`，含 Resources、ESP-IDF、FAQ）。
⚠️ 其中 `wiki-01-main.pdf` 与 `wiki-02-main.pdf` 是主页面的两份不同打印（2.73MB vs 1.53MB），
先比对再判读 —— 差的 1.2MB 很可能就是图。

已知必须回答的问题（现在一个都没有来源）：

- **BUSY 是高有效还是低有效** —— 写反会导致刷屏死等，这是本板的头号杀手；
- **局刷区域是否必须按 8 像素对齐** —— 这条决定 `ui.cpp` 里 `bsp_ui_status()` 的行定位抽象成不成立，
  是**架构层面**的依赖，不只是一个参数；
- 墨水屏驱动芯片型号、面板分辨率、全刷/局刷耗时、LUT 波形表。

先去 Resources 页抽外链拿原理图和示例包；驱动芯片手册多半也挂在那里。
本板 `BSP_UI_REALTIME=0`、无背光，判读方式与其它四块都不同。

### 7.2 `amoled_206`

现状：`v0.1.0 / draft`，7 个宏，`hardware_config.md` 同样只有「未测」。
已入仓 7 份 PDF（`archive/amoled_206/`）。
⚠️ `wiki-06` 与 `wiki-07` 是同一页 XiaoZhi 教程的两份打印，差 8 倍体积，需比对。

已知缺口：

- **QSPI 时钟频率** —— 跑超会花屏，且没有编译期信号；
- AMOLED 驱动 IC 型号与初始化寄存器序列（QSPI 总线，与 0.85 的普通 SPI + GC9107 完全不同）；
- 触摸控制器型号；
- **PMIC 型号与电池分压系数** —— 本板是 PMIC 电源管理，不是 0.85 那种 GPIO 锁存模型，
  **不要照抄 0.85 的 ×3.0**。

`bsp_caps.h` 里 `BSP_HAS_TOUCH=1` 但触摸控制器型号未知 —— 先取证再决定这个宏留不留。

### 7.3 `lcd_085` —— 性质不同，最后做

现状：`v0.9.1 / draft`，45 个宏，**其中很多是六次实机验证得来的 `[OK]`**。
它缺的不是引脚，是 `docs/SOURCES.md` —— 这块板压根**没有这个文件**，
45 个宏的来源只散落在行内注释里，`check_status_sync.py` 的 R2/R3 对它形同虚设。

所以这块板的任务是**补建 `SOURCES.md`**，把已有的 45 条来源登记成表，
并用已入仓的 7 份 PDF（`archive/lcd_085/`，含 AI 应用教程、ESP-IDF 篇）与之交叉核对。

> ⚠️ **不要动任何 `[OK]` 的值。** 那些是实机结论，比文档可信。
> 文档与 `[OK]` 冲突时，**是文档错了** —— 0.85 的官方文档已知把 KEY/PWR 写反、
> 把 offset 写成 (2,1)（正确是 (0,32)）、把 SD 写成 SPI（实际是 SDIO）。
> 发现新的冲突，记进 `SOURCES.md` §4，不要改代码。

### 7.4 `touch_lcd_154` —— 顺带补一次交叉核对

现状：`v0.9.1 / draft`，46 个宏，显示/按键/I2C 已有实机 `[OK]`，`SOURCES.md` 完整。
已入仓 8 份 PDF（`archive/touch_lcd_154/`），比当初建档时多出 User Guide、
Firmware Flashing、AI 应用教程等**从未读过的页面**。

任务不是重建，是拿这批新页面与现有 46 条来源对撞，重点补两个已知空白：
**电池分压比**（现在的 3.0f 是照抄 0.85 的推定值，本板从未标定）和
**背光是否 PWM 可调**（无任何来源）。原理图仍未取，Resources 页里应该有直链。

同样适用 §7.3 那条：**不要动任何 `[OK]` 的值。**

### 7.5 每块板的交付标准

照 §6 的收尾清单逐项打勾。额外注意：

- 三块板**都没有实物**，因此**一个 `[OK]` 都不许写**，成熟度全部停在 `draft`；
- 改了引脚值 → 按 [VERSIONING.md](VERSIONING.md) §3.1.1 记 MINOR，
  CHANGELOG 必须有 `### 撤回` 段，逐条列「旧值 → 新值」与理由；
- 区分**来源错**（资料本身有问题）与**推断错**（我们在资料之上补了未标注的假设）。
  `geek` v0.2.0 的四个错全是后者，CHANGELOG 里专门写明了 —— 照那个格式写。

## 附录：校验值放在哪

**本文不抄一份 sha256 表。** 校验值的唯一真值来源是各板的
`boards/<id>/docs/refs/archive.json`，由 `--manifest` 生成、`--verify` 使用。

在文档里再抄一遍，就是给自己造第二个会漂的真值来源 —— 这个仓库
已经因为「同一事实写在两处」吃过亏（见 `touch_lcd_154` 的 hardware_config.md
那条注记）。要看校验值就去读那个 json，或者直接跑：

```bash
python tools/harvest_pdf.py --verify geek
```
