# Cardputer-Adv 资料来源档案

> 范围：本目录归档 Cardputer-Adv（SKU K132-Adv）控制端资料，不代表已经建立 Cardputer BSP 或验证任何硬件参数。

## 已归档资料

| 类型 | 文件 | 本地位置 | 状态 |
|---|---|---|---|
| 产品资料 PDF | [Cardputer-Adv 官方 PDF](https://m5stack.oss-cn-shenzhen.aliyuncs.com/resource/docs/static/pdf/static/en/core/Cardputer-Adv.pdf)，13 页，A4，更新于 2026-07-31 | `archive/cardputer/wiki-01-cardputer-adv.pdf` | 已校验 SHA-256；待完整技术判读 |

资料清单与校验值保存在 [refs/archive.json](refs/archive.json)。原始 PDF 位于不入库的 `archive/cardputer/`；可用 `python tools/harvest_pdf.py --verify cardputer` 检查。

## 已知范围

Cardputer-Adv 使用 Stamp-S3A（ESP32-S3FN8）、1.14 英寸 ST7789V2 屏幕与 56 键键盘，并支持 Arduino、ESP-IDF 与 PlatformIO。它作为 BLE 协议控制端接入；GPIO、供电时序、键盘矩阵和烧录流程尚未作实机验证。

## 待补资料

- 官方 Arduino / PlatformIO BLE Central 示例。
- 引脚图或原理图，以及烧录与串口使用说明。
