# ESP32-S3-Touch-AMOLED-2.06 硬件说明

参数来源与撤回记录见 [SOURCES.md](SOURCES.md)。本文件只记录**外设验证状态**。

## 外设验证总表

最近一次实机验证：**2026-08-11 / COM13 / MAC: 28:84:85:90:bf:ac**

本板已完成阶段 1 首次实机烧录，芯片指纹（ESP32-S3 QFN56 v0.2）、Flash (32MB, 0xc84019)、PSRAM (8MB OPI, 读写比对校验 OK)、USB CDC 及 Wi-Fi 扫描已成功实机验证。

| 外设 | 器件 | 标记 | 状态 |
|---|---|---|---|
| Flash 闪存 | GD25Q256 / 32MB | `[OK]` | ✅ 实机验证通过 (`esptool flash_id` 识别 `0xc84019` 32MB，`test_flash()` 跑通 32.0MB) |
| PSRAM 伪静态内存 | ESP32-S3R8 (8MB OPI) | `[OK]` | ✅ 实机验证通过 (`test_psram()` 跑通 `8386295 B (8.0MB) rw1023KB OK` 伪随机逐字节比对全对) |
| USB 串口 | USB-Serial-JTAG CDC | `[OK]` | ✅ 实机验证通过 (HWCDC 通讯正常，日志实时捕获) |
| 共享 I2C 总线 | SDA15 / SCL14 | `[OK]` | ✅ 实机验证通过 (预扫与开轨后扫均响应 6 个器件: 0x18, 0x34, 0x38, 0x40, 0x51, 0x6B) |
| PMIC 电源管理 | AXP2101 I2C (0x34) | `[OK]` | ✅ 实机验证通过 (Chip ID 0x4A, VBUS 5035mV 5V检测通过, 5通道 ADC 及开轨成功) |
| 触摸屏 | FT3168 I2C (0x38) | `[REF]` | ⚠️ v0.6.0 已实现 `bsp_touch_*` 最小轮询 API；待实机确认 DeviceID=0x03、坐标跟手、TP_INT 低脉冲 |
| 六轴 IMU | QMI8658C I2C (0x6B) | `[REF]` | ✅ 原理图 QMI8658C (SDA15/SCL14/INT1: 21) |
| RTC 时钟 | PCF85063ATL I2C (0x51) | `[REF]` | ✅ 原理图 PCF85063 (SDA15/SCL14/INT: 39) |
| TF 卡槽 | SPI/SDMMC 模式 | `[REF]` | ✅ 原理图与 Demo (CMD1/CLK2/D0:3/CS17) 吻合 |
| 音频 Codec | ES8311 I2C + I2S | `[REF]` | ✅ 原理图 (MCLK16/SCLK41/LRCK45/DSDIN40) |
| 麦克风 ADC | ES7210 I2C + I2S | `[REF]` | ✅ 原理图 (MCLK16/SCLK41/LRCK45/ASDOUT42) |
| AMOLED 显示 | CO5300 410x502 QSPI | `[OK]` | ✅ 实机验证通过 (Arduino_GFX + CO5300 驱动 20MHz QSPI，5组校准图案成功运行) |
| 功放与扬声器 | NS4150B | `[REF]` | ✅ 原理图 PA_CTRL (GPIO46) |
| 按键 | BOOT / Key1 | `[REF]` | ✅ 原理图 Key1 (GPIO0) |
| 电源按键/控制 | PWR Key / SYS_OUT | `[REF]` | ✅ 原理图 (GPIO10) 关联 AXP2101 / PWR |

`bsp_caps.h` 里 `BSP_HAS_DISPLAY=1`、`BSP_HAS_TOUCH=1` 表示对应 `bsp_*` 接口已经存在；但 draft 阶段的 `[REF]` 引脚/寄存器仍要等实机日志与肉眼判读后才能升级 `[OK]`。

## 4 项优先取证关键结论

1. **QSPI 时钟频率**：官方 Demo 中使用默认 `Arduino_ESP32QSPI` 总线配置，未显式传参设置 Clock 频率。目前记录为已知缺口，不凭空推测。
2. **AMOLED 驱动 IC 与初始化**：驱动芯片为 **CO5300**（QSPI 总线，分辨率 410x502，offset_x=22, offset_y=0）。核心初始化命令表已抄录在 `SOURCES.md` §4.2。
3. **触摸控制器型号**：控制器确定为 **FT3168**（I2C 地址 0x38），v0.6.0 起 `bsp_caps.h` 中 `BSP_HAS_TOUCH=1`（已实现 `bsp_touch_*` 最小轮询接口；坐标方向与 TP_INT 仍待实机确认）。
4. **PMIC 电源管理与电池检测**：电源芯片为 **AXP2101**（I2C 地址 0x34），电池电压测量完全依赖 AXP2101 内部 14-bit ADC，**绝对不要套用 0.85 板的 GPIO 分压系数 (×3.0)**。

## 拿到实物后怎么验证

1. **AMOLED 屏点亮**：由于 AMOLED 无独立背光 (BSP_HAS_BACKLIGHT=0)，不亮时先检查 AXP2101 是否给屏供电，以及 CO5300 初始化序列 `0x11` (SLPOUT) 与 `0x29` (DISPON) 是否正常执行。5 组彩色判读图案只作为诊断入口保留，正常启动通过 `BSP_DISPLAY_BOOT_CALIBRATION=0` 关闭，避免留屏在 RGB 闪烁/品红横条。
2. **触摸屏测试**：烧录 v0.6.0 后读取 `Touch` / `TpInt` 自检行；用手指划过屏幕，确认屏幕青色点跟随手指、串口出现 `[tp] DOWN/UP`，并观察 TP_INT (GPIO38) 在触摸时出现低脉冲/状态变化。
3. **AXP2101 读数验证**：通过 I2C 开启 AXP2101 的 ADC 功能，读取 VBUS / VBAT / SYS 电压，对比万用表实测值。
4. **TF 卡 / IMU / RTC / 音频验证**：按原理图对应 GPIO 进行总线与外设响应测试。

每确认一项，把 `bsp_pins.h` 对应行的 `[REF]` 改成 `[OK]` 并回填本表和 CHANGELOG。
