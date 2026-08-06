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
