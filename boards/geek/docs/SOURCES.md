# ESP32-S3-GEEK 资料来源档案

> 本档案只记录**实际拿到并读过**的资料。未获取的一律进第 2 节，不得出现在第 1、3、4 节。
> 第 3 节的「来源」必须与 `bsp_pins.h` 行内标记文字一致 —— `tools/check_status_sync.py` 会交叉比对。

## 1. 已获取的资料

| # | 类型 | 名称/URL | 获取日期 | 本地路径 | 是否读完 |
|---|---|---|---|---|---|
| 1 | Wiki | https://docs.waveshare.com/ESP32-S3-GEEK | 2026-08-05 | — | 是 |

## 2. 未能获取的资料

| 类型 | 找过哪些地方 | 影响 |
|---|---|---|
| 原理图 PDF | Wiki 页面资源区 | 引脚无法与 wiki 交叉核对，全部维持 `[DOC]` |
| ESP-IDF BSP 源码 | 未查找 | 缺面板 GRAM 尺寸与偏移，0.85 的偏移 bug 就是这类参数引起的 |
| Arduino 示例 / Demo 包 | 未查找 | 同上 |
| SD 卡槽相关资料 | 未查找 | wiki 提到本板带 TF 卡槽，但引脚未登记，`BSP_HAS_SDCARD` 暂置 0 |

## 3. 关键参数来源对照

| 参数 | 值 | 来源 | 位置 |
|---|---|---|---|
| BSP_PIN_LCD_SCLK | 7 | Wiki | Wiki Hardware Pinout |
| BSP_PIN_LCD_MOSI | 6 | Wiki | Wiki Hardware Pinout |
| BSP_PIN_LCD_MISO | -1 | Wiki | Wiki Hardware Pinout |
| BSP_PIN_LCD_DC | 8 | Wiki | Wiki Hardware Pinout |
| BSP_PIN_LCD_RST | 9 | Wiki | Wiki Hardware Pinout |
| BSP_PIN_LCD_CS | 10 | Wiki | Wiki Hardware Pinout |
| BSP_PIN_LCD_BL | 11 | Wiki | Wiki Hardware Pinout |
| BSP_PIN_BTN_BOOT | 0 | Wiki | Wiki Hardware Pinout |
| BSP_PIN_BTN_KEY0 | 36 | Wiki | Wiki Hardware Pinout |

**已知缺口**：面板 GRAM 尺寸与偏移、SD 卡引脚、UART 桥接引脚 —— 尚未定义进 `bsp_pins.h`。

## 4. 存疑与冲突

目前只有 wiki 一份资料，**无法交叉核对，因此本节为空不代表无冲突**。

拿到原理图后需优先核对：`BSP_PIN_BTN_KEY0`（本板作为 `BSP_BTN_A` 的映射目标，0.85 上 KEY/PWR 接反的原始 bug 正是这类映射错误）、LCD 偏移量。

## 5. 本板与 0.85 的结构性差异

- U 盘形态，无电池、无音频、无蜂鸣器、无电源锁存 —— 是能力矩阵的试金石（E3）。
