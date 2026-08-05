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
