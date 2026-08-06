---
name: board-source-harvesting
description: 从官方资料（wiki PDF、原理图、示例包）为 boards/<id>/ 取证并写出 bsp_pins.h / SOURCES.md / hardware_config.md 的规程。当任务涉及新板建档、修订引脚、核对引脚来源、读 Waveshare wiki 或原理图 PDF、判断某个引脚值可不可信、或用户提供了硬件资料文件时使用。
---

# 板级资料取证

**完整规程在 [docs/SOURCE_HARVESTING.md](../../../docs/SOURCE_HARVESTING.md)，开工前整篇读一遍。**
本文件只放不读文档也绝不能违反的几条，以及命令速查。

首个完整样例：`boards/geek/` v0.2.0 —— 从 4 个错引脚到原理图重建的全过程。

**待办的板与各自的重点在 [SOURCE_HARVESTING.md §7 工作队列](../../../docs/SOURCE_HARVESTING.md)，
接手前先读那一节确认自己该做哪块、哪些问题必须回答。**

## 三条铁律

1. **引脚的真值在原理图里，不在 wiki 正文里。**
   wiki 正文的作用是告诉你原理图在哪（直链在 Resources 子页）。
   `geek` v0.1.0 的 9 个宏有 4 个错，来源全注为一个**并不存在的** wiki 章节。

2. **抓取失败只能记入 `SOURCES.md` §2「未能获取」。**
   永远不能升格为「这份资料没有这个内容」。污染一个引脚是错一个参数；
   污染「资料能不能用」的判断，会把后续取证整体导向错误方向。
   同理「主页没有」≠「wiki 没有」。

3. **没有实物就一个 `[OK]` 都不许写。**
   两个官方来源互证只到 `[REF]`。只有实机串口日志 + 照片能给 `[OK]`。

## 命令速查

```bash
# ⓪ 入仓：把原件从下载目录**移进** archive/<board>/（移动不是复制，见下）
python tools/harvest_pdf.py --ingest <board_id> "<下载目录>"

# ① 抽正文/原图/外链 —— 第一步永远是看外链里有没有原理图和示例包
python tools/harvest_pdf.py <输出目录> <a.pdf> [b.pdf ...]

# ② 原理图网络名 ↔ GPIO 配对（按坐标，不按阅读顺序）
python tools/harvest_pdf.py --pairs <schematic.pdf>

# ③ 读不清就栅格化放大（坐标用 ② 打印的 PDF 点）
python tools/harvest_pdf.py --crop <pdf> <out.png> <x0> <y0> <x1> <y1> [page] [dpi] [zoom]

# ④ 原件仓（archive/<board>/，不入库）与其被跟踪的清单
python tools/harvest_pdf.py --manifest <board_id>   # 扫成清单，然后手工补 url/kind/note
python tools/harvest_pdf.py --verify   <board_id>   # 校验本地原件
python tools/harvest_pdf.py --fetch    <board_id>   # 按 url 重下缺失项

# ⑤ 收尾
python tools/check_status_sync.py && python tools/check_layering.py
pio run -e lcd_085 -e touch_lcd_154 -e epaper_154 -e amoled_206 -e geek
```

## 最容易栽的四个坑

| 坑 | 症状 | 对策 |
|---|---|---|
| 通用教程页用**别的板**的引脚 | 页面开头写着 "uses the ESP32-S3-Zero as a reference example" | 这类页面一个引脚值都不取，只认 `*-Demo.zip` 里的板级代码 |
| 按阅读顺序给标签配对 | `extract_text()` 把并排的网络名和 GPIO 拆散 | 用 `--pairs`；它配不出来的项必须人眼看图 |
| 只读 `.txt` 漏掉图里的字 | 整节正文是空的 | 抽出的每张图都要看。排针标号常常只有丝印图有 |
| 缺参数就从别的板抄 | 制造一个看起来有来源的假值 | 缺就缺着，写进「已知缺口」 |

## 交叉核对（写进 bsp_pins.h 之前）

- 原理图与示例代码是不是同一个数？
- 这个 GPIO 有没有在别处已被占用？（`geek` 的 `BTN_KEY0=36` 撞了 `SD_SCK=36`）
- 板载资源清单里到底有没有这个器件？（`geek` 只有一个 BOOT 键，`KEY0` 是凭空多出来的）

## 归档

入库：原理图 PDF、引用过的示例源文件、判读用图、wiki 正文抽取 → `boards/<id>/docs/refs/`。
不入库：wiki 页面 PDF 原件、完整示例包 → `archive/<id>/`（在 `.gitignore` 里）。

**入仓一律用 `--ingest`，它移动而不是复制**：同一份资料在两处存在，就又是一个
会漂的真值来源，哪天谁改了其中一份没有任何机制能发现。下载目录归档后必须是空的。

**不被跟踪的文件夹会悄无声息地消失**（GEEK 的 wiki 主页 PDF 就是这么没的，
而那页恰好是丝印图的来源）。所以清单 `docs/refs/archive.json` 必须入库，
并区分 `kind`：`download` 能 `--fetch` 自动重下；`print` 是打印出来的网页，
只能人工重打且 sha256 一定不同。文件丢了**不要删清单条目**，让它留成 `missing`。

> `boards/*/docs/` 已在 `platformio.ini` 的 `build_src_filter` 里排除。
> 少了这条，归档的示例 `.cpp` 会被当成板级源码编译，直接构建失败。

改了引脚值 → 版本按 [VERSIONING.md](../../../docs/VERSIONING.md) §3.1.1 走（draft 板记 MINOR，
且 CHANGELOG 必须有 `### 撤回` 段）。`bsp_caps.h` / `CHANGELOG.md` / `docs/BOARD_MATRIX.md` 三处同步。
