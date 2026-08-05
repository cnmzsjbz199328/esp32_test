# ESP32-S3-Touch-AMOLED-2.06 资料来源档案

> 本档案只记录**实际拿到并读过**的资料。未获取的一律进第 2 节，不得出现在第 1、3、4 节。
> 第 3 节的「来源」必须与 `bsp_pins.h` 行内标记文字一致 —— `tools/check_status_sync.py` 会交叉比对。

## 1. 已获取的资料

| # | 类型 | 名称/URL | 获取日期 | 本地路径 | 是否读完 |
|---|---|---|---|---|---|
| 1 | Wiki | https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-2.06 | 2026-08-05 | — | 是 |

## 2. 未能获取的资料

| 类型 | 找过哪些地方 | 影响 |
|---|---|---|
| 原理图 PDF | Wiki 页面资源区 | 引脚无法与 wiki 交叉核对，全部维持 `[DOC]` |
| ESP-IDF BSP 源码 | 未查找 | 缺 QSPI 时钟频率、AMOLED 初始化寄存器序列 |
| PMIC 手册 | 未查找 | 电源/电池相关能力宏一律置 0 |
| Arduino 示例 / Demo 包 | 未查找 | 同上 |

## 3. 关键参数来源对照

| 参数 | 值 | 来源 | 位置 |
|---|---|---|---|
| BSP_PIN_AMOLED_CS | 9 | Wiki | Wiki section Hardware |
| BSP_PIN_AMOLED_SCK | 10 | Wiki | Wiki section Hardware |
| BSP_PIN_AMOLED_D0 | 11 | Wiki | Wiki section Hardware |
| BSP_PIN_AMOLED_D1 | 12 | Wiki | Wiki section Hardware |
| BSP_PIN_AMOLED_D2 | 13 | Wiki | Wiki section Hardware |
| BSP_PIN_AMOLED_D3 | 14 | Wiki | Wiki section Hardware |
| BSP_PIN_BTN_BOOT | 0 | Wiki | Wiki section Hardware |

**已知缺口**：QSPI 时钟频率、AMOLED 驱动 IC 型号与初始化序列、触摸控制器、PMIC 型号与电池分压系数 —— 尚未定义进 `bsp_pins.h`。

## 4. 存疑与冲突

目前只有 wiki 一份资料，**无法交叉核对，因此本节为空不代表无冲突**。

拿到 ESP-IDF BSP 源码后需优先核对：QSPI 时钟频率（跑超会花屏）、电池分压系数 —— 0.85 上的 ×3.0 只在 `bsp_power_manager.c` 里，wiki 没有。

## 5. 本板与 0.85 的结构性差异

- QSPI 总线驱动 AMOLED（0.85 是普通 SPI + GC9107），显示抽象需验证是否覆盖。
- 带 PMIC 电源管理，与 0.85 的 GPIO 锁存模型不同。
