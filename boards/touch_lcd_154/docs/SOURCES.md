# ESP32-S3-Touch-LCD-1.54 资料来源档案

> 本档案只记录**实际拿到并读过**的资料。未获取的一律进第 2 节，不得出现在第 1、3、4 节。
> 第 3 节的「来源」必须与 `bsp_pins.h` 行内标记文字一致 —— `tools/check_status_sync.py` 会交叉比对。

## 1. 已获取的资料

| # | 类型 | 名称/URL | 获取日期 | 本地路径 | 是否读完 |
|---|---|---|---|---|---|
| 1 | Wiki | https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.54 | 2026-08-05 | — | 是 |

## 2. 未能获取的资料

| 类型 | 找过哪些地方 | 影响 |
|---|---|---|
| 原理图 PDF | Wiki 页面资源区 | 引脚无法与 wiki 交叉核对，全部维持 `[DOC]` |
| ESP-IDF BSP 源码 | 未查找 | 0.85 的经验是 I2S DIN、电池分压、面板 GRAM 尺寸只存在于 BSP 源码，本板同类参数目前空白 |
| Arduino 示例 / Demo 包 | 未查找 | 同上 |
| PMIC 手册 | 未查找 | 电源相关能力宏一律置 0 |

## 3. 关键参数来源对照

| 参数 | 值 | 来源 | 位置 |
|---|---|---|---|
| BSP_PIN_LCD_SCLK | 4 | Wiki | Wiki section 3 |
| BSP_PIN_LCD_MOSI | 6 | Wiki | Wiki section 3 |
| BSP_PIN_LCD_MISO | -1 | Wiki | Wiki section 3 |
| BSP_PIN_LCD_DC | 7 | Wiki | Wiki section 3 |
| BSP_PIN_LCD_RST | 8 | Wiki | Wiki section 3 |
| BSP_PIN_LCD_CS | 5 | Wiki | Wiki section 3 |
| BSP_PIN_LCD_BL | 15 | Wiki | Wiki section 3 |
| BSP_PIN_BTN_BOOT | 0 | Wiki | Wiki section 2 |

**已知缺口**：触摸控制器型号、触摸 I2C 地址与中断脚、面板 GRAM 尺寸与偏移、模组 Flash/PSRAM 型号 —— wiki 上均查不到，尚未定义进 `bsp_pins.h`。

## 4. 存疑与冲突

目前只有 wiki 一份资料，**无法交叉核对，因此本节为空不代表无冲突**。

拿到原理图后需优先核对：触摸中断脚、背光是否 PWM 可调、`LCD_BL` 高有效还是低有效。

## 5. 本板与 0.85 的结构性差异

- 240x240 LCD + 电容式触摸屏（0.85 无触摸）。
- 无音频、无 RGB 灯珠、无 SD、无电池与电源锁存。
