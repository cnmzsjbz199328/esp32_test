# ESP32-S3-ePaper-1.54 资料来源档案

> 本档案只记录**实际拿到并读过**的资料。未获取的一律进第 2 节，不得出现在第 1、3、4 节。
> 第 3 节的「来源」必须与 `bsp_pins.h` 行内标记文字一致 —— `tools/check_status_sync.py` 会交叉比对。

## 1. 已获取的资料

| # | 类型 | 名称/URL | 获取日期 | 本地路径 | 是否读完 |
|---|---|---|---|---|---|
| 1 | Wiki | https://docs.waveshare.com/ESP32-S3-ePaper-1.54 | 2026-08-05 | — | 是 |

## 2. 未能获取的资料

| 类型 | 找过哪些地方 | 影响 |
|---|---|---|
| 原理图 PDF | Wiki 页面资源区 | 引脚无法与 wiki 交叉核对，全部维持 `[DOC]` |
| 墨水屏驱动芯片手册 | 未查找 | BUSY 极性、局刷区域对齐约束未知，直接影响 `bsp_ui_flush()` 的实现 |
| ESP-IDF BSP 源码 | 未查找 | 缺刷新时序与 LUT 波形表 |
| Arduino 示例 / Demo 包 | 未查找 | 同上 |

## 3. 关键参数来源对照

| 参数 | 值 | 来源 | 位置 |
|---|---|---|---|
| BSP_PIN_EPD_BUSY | 13 | Wiki | Wiki section PINOUT |
| BSP_PIN_EPD_RST | 12 | Wiki | Wiki section PINOUT |
| BSP_PIN_EPD_DC | 11 | Wiki | Wiki section PINOUT |
| BSP_PIN_EPD_CS | 10 | Wiki | Wiki section PINOUT |
| BSP_PIN_EPD_CLK | 9 | Wiki | Wiki section PINOUT |
| BSP_PIN_EPD_DIN | 8 | Wiki | Wiki section PINOUT |
| BSP_PIN_BTN_BOOT | 0 | Wiki | Wiki section PINOUT |

**已知缺口**：面板分辨率与 LUT、全刷/局刷耗时、BUSY 有效电平、驱动芯片型号 —— 尚未定义进 `bsp_pins.h`。

## 4. 存疑与冲突

目前只有 wiki 一份资料，**无法交叉核对，因此本节为空不代表无冲突**。

拿到驱动芯片手册后需优先核对：BUSY 高有效还是低有效（写反会导致刷屏死等）、局刷区域是否必须按 8 像素对齐 —— 后者决定 `bsp_ui_status()` 的行定位抽象是否成立。

## 5. 本板与 0.85 的结构性差异

- 墨水屏无实时刷新与背光：`BSP_UI_REALTIME=0`、`BSP_HAS_BACKLIGHT=0`。
- 所有 UI 操作在缓冲区累积，`bsp_ui_flush()` 是唯一物理刷屏出口（见 [boards/epaper_154/ui.cpp](../ui.cpp)）。
