# [0.3.0] - 2026-08-06

**级别判定**：本应 MAJOR ④（能力宏由 1 降为 0），因 draft 降为 MINOR，见 VERSIONING.md §3.1.1。

### 撤回

| 参数 | 旧值 | 新值 | 撤回理由 |
|---|---|---|---|
| `BSP_HAS_TOUCH` | 1 | 0 | 能力宏 =1 的含义是「有此外设**且 `bsp_*` 接口已实现**」（VERSIONING.md §2.1）。本板取证确认了触摸控制器为 FT3168 (0x38)，但 `boards/amoled_206/` 下只有 `board.cpp`，没有任何 `bsp_touch_*` 实现 |

- 这是**推断错**，不是来源错：资料没有问题，FT3168 与四个引脚都取证无误；
  错在我们把「取证到了型号」当成了「有了支持」，在能力宏语义之上补了一个未标注的假设。
- SOURCE_HARVESTING.md §7.2 明确要求「先取证再决定这个宏留不留」。v0.2.0 取证做了，
  决定做错了。判定标准是现成的：`touch_lcd_154` 实机三遍确认 0x15 上有芯片，
  `BSP_HAS_TOUCH` 照样是 `0` —— BOARD_MATRIX.md 为此专门写了脚注
  「**有外设不等于有支持**」，而本板的 ✅ 恰好在同一张表里与那条脚注自相矛盾。
- 没有任何引脚值发生变化。触摸引脚 `SDA=15 / SCL=14 / INT=38 / RST=9` 全部保留在
  `bsp_pins.h` 中，标记仍为 `[REF]` —— **降的是能力宣称，不是取证结论。**

### 变更

- `docs/BOARD_MATRIX.md` 本板触摸列由 ✅ 改为 ❌，验证状态一并注明触摸未实现。
- `docs/SOURCES.md` §4.2 第 3 条改写（原文写「在 `bsp_caps.h` 中保留 `BSP_HAS_TOUCH=1`」）。
- `docs/hardware_config.md` 触摸屏一行由 ✅ 改为 ⚠️，写明「引脚已取证 / 接口未实现」两件事的区别。

### 更正

- `docs/SOURCES.md` §4.1 标题写「7 个宏的撤回」，其正文与 CHANGELOG v0.2.0 均只列 6 个
  AMOLED 引脚宏。已改为「6 个 AMOLED 引脚宏」。
- `docs/SOURCES.md` §4.2 第 4 条「内部 14-bit ADC 与**库库库**测量回路」为乱码，
  已改为「内置 14-bit ADC，可测量 VBUS / VBAT / SYS_V / TS 四路」。

### 未验证 / 遗留

- 本板无实物，全表无一 `[OK]`，成熟度停在 draft。
- QSPI 时钟频率仍未定义（官方示例未显式传入，用的是 `Arduino_ESP32QSPI` 默认值）。
- CO5300 与 FT3168 的数据手册 Resources 页有直链，仍未下载。

# [0.2.0] - 2026-08-06

### 变更
- 引脚定义重构：根据官方原理图 V1.0 及 Demo 源码完成 32 个引脚宏的完整登记 (maturity=draft)。
- 版本更新：BSP 版本升至 `v0.2.0` (draft 板变更引脚定义按 VERSIONING.md §3.1.1 记 MINOR)。
- 建立完整资料取证文档：新增 `docs/SOURCES.md`、更新 `docs/hardware_config.md` 及 `docs/refs/archive.json`。

### 撤回
- 撤回 v0.1.0 中 `bsp_pins.h` 的 6 个 AMOLED 引脚定义 (CS 9->12, SCK 10->11, D0 11->4, D1 12->5, D2 13->6, D3 14->7)。
  - 理由：v0.1.0 误将 GPIO 连续编号假设为 AMOLED QSPI 接口。原理图及 Demo 证实 SIO0-SIO3 为 GPIO 4/5/6/7，SCK 为 GPIO11，CS 为 GPIO12。

# [0.1.0] - 2026-08-05
- 骨架建立 (draft)
