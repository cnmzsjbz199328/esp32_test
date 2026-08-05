# [1.0.0] - 2026-08-05

### 变更
- 重构并迁移至 `boards/lcd_085/`
- 引脚定义添加 `BSP_PIN_` 前缀
- 抽出纯芯片驱动 `lib/es7210`
- 修正 6 处文档与注释自相矛盾

### 验证快照
| 项 | 值 |
|---|---|
| 验证日期 | 2026-08-05 |
| 硬件 | ESP32-S3-LCD-0.85，SKU 33878，含 1000mAh 电池 + 32GB SDHC |
| platform | espressif32@7.0.1 |
| 关键库 | LovyanGFX 1.2.26, FastLED 3.10.3 |
| 自检结果 | 11 PASS / 0 WARN / 0 FAIL |
| 证据 | baseline/size_before.txt |
| 验证人 | Antigravity AI |

### 未验证 / 遗留
- 充电检测 GPIO3：需放电至 4.0V 以下再插 USB 复测
- BLE：与 WiFi 共射频，未单独验证
- 四麦 TDM：当前仅 MIC1+MIC2
