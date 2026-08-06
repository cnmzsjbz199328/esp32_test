# ESP32-S3-Touch-AMOLED-2.06 硬件说明

参数来源与撤回记录见 [SOURCES.md](SOURCES.md)。本文件只记录**外设验证状态**。

## 外设验证总表

最近一次实机验证：**从未有过。本板无实物。**

下表所有 ✅ 的含义都只是「两个官方一手来源（原理图与示例代码）互相印证」，**不等于跑通过**。
本板一个 `[OK]` 都没有，`maturity` 维持 `draft`。

| 外设 | 器件 | 标记 | 状态 |
|---|---|---|---|
| AMOLED 显示 | CO5300 410x502 QSPI | `[REF]` | ✅ 原理图与官方示例 pin_config.h / Arduino_CO5300 逐脚一致（CS12/SCK11/D0-D3: 4,5,6,7/RST8/TE13） |
| 触摸屏 | FT3168 I2C (0x38) | `[REF]` | ⚠️ 引脚已取证（原理图与 Demo pin_config.h 逐脚一致：SDA15/SCL14/INT38/RST9），但 `BSP_HAS_TOUCH=0` —— 无 `bsp_touch_*` 实现 |
| PMIC 电源管理 | AXP2101 I2C (0x34) | `[REF]` | ✅ 原理图与 Demo 逐脚一致；内部 14-bit ADC 读取电池电压，**无 GPIO 分压网络** |
| 六轴 IMU | QMI8658C I2C (0x6B) | `[REF]` | ✅ 原理图 QMI8658C (SDA15/SCL14/INT1: 21) |
| RTC 时钟 | PCF85063ATL I2C (0x51) | `[REF]` | ✅ 原理图 PCF85063 (SDA15/SCL14/INT: 39) |
| TF 卡槽 | SPI/SDMMC 模式 | `[REF]` | ✅ 原理图与 Demo (CMD1/CLK2/D0:3/CS17) 吻合 |
| 音频 Codec | ES8311 I2C + I2S | `[REF]` | ✅ 原理图 (MCLK16/SCLK41/LRCK45/DSDIN40) |
| 麦克风 ADC | ES7210 I2C + I2S | `[REF]` | ✅ 原理图 (MCLK16/SCLK41/LRCK45/ASDOUT42) |
| 功放与扬声器 | NS4150B | `[REF]` | ✅ 原理图 PA_CTRL (GPIO46) |
| 按键 | BOOT / Key1 | `[REF]` | ✅ 原理图 Key1 (GPIO0) |
| 电源按键/控制 | PWR Key / SYS_OUT | `[REF]` | ✅ 原理图 (GPIO10) 关联 AXP2101 / PWR |

`bsp_caps.h` 里 `BSP_HAS_DISPLAY=1`、`BSP_HAS_TOUCH=1` 在 draft 阶段的含义是「本板有此外设 + 引脚已取证」，**不含"接口已实现"** ——
本板 `board.cpp` 目前仍是骨架/基础实现。

## 4 项优先取证关键结论

1. **QSPI 时钟频率**：官方 Demo 中使用默认 `Arduino_ESP32QSPI` 总线配置，未显式传参设置 Clock 频率。目前记录为已知缺口，不凭空推测。
2. **AMOLED 驱动 IC 与初始化**：驱动芯片为 **CO5300**（QSPI 总线，分辨率 410x502，offset_x=22, offset_y=0）。核心初始化命令表已抄录在 `SOURCES.md` §4.2。
3. **触摸控制器型号**：控制器确定为 **FT3168**（I2C 地址 0x38），`bsp_caps.h` 中 `BSP_HAS_TOUCH=1` 予以保留。
4. **PMIC 电源管理与电池检测**：电源芯片为 **AXP2101**（I2C 地址 0x34），电池电压测量完全依赖 AXP2101 内部 14-bit ADC，**绝对不要套用 0.85 板的 GPIO 分压系数 (×3.0)**。

## 拿到实物后怎么验证

1. **AMOLED 屏点亮**：由于 AMOLED 无独立背光 (BSP_HAS_BACKLIGHT=0)，不亮时先检查 AXP2101 是否给屏供电，以及 CO5300 初始化序列 `0x11` (SLPOUT) 与 `0x29` (DISPON) 是否正常执行。
2. **触摸屏测试**：拉高 TP_RESET (GPIO9)，初始化 I2C (SDA15/SCL14)，向 0x38 发送读取请求，响应触控坐标与 TP_INT (GPIO38) 中断。
3. **AXP2101 读数验证**：通过 I2C 开启 AXP2101 的 ADC 功能，读取 VBUS / VBAT / SYS 电压，对比万用表实测值。
4. **TF 卡 / IMU / RTC / 音频验证**：按原理图对应 GPIO 进行总线与外设响应测试。

每确认一项，把 `bsp_pins.h` 对应行的 `[REF]` 改成 `[OK]` 并回填本表和 CHANGELOG。
