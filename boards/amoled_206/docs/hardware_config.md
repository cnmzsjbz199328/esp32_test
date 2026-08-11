# ESP32-S3-Touch-AMOLED-2.06 硬件说明

参数来源与撤回记录见 [SOURCES.md](SOURCES.md)。本文件只记录**外设验证状态**。

## 外设验证总表

最近一次实机验证：**2026-08-11 / COM13 / MAC: 28:84:85:90:bf:ac**

本板已完成阶段 1 首次实机烧录，芯片指纹（ESP32-S3 QFN56 v0.2）、Flash (32MB, 0xc84019)、PSRAM (8MB OPI, 读写比对校验 OK)、USB CDC、Wi-Fi 扫描、AMOLED 显示、FT3168 Touch、QMI8658C IMU 和 TF 卡 1-bit SDMMC 已成功实机验证。v0.11.0 已接入 PCF85063 RTC 最小自检，实机确认寄存器读数、秒跳变与 RAM byte 写读恢复成立，但 OS 位为 1，RTC 时间可信度保持 WARN。v0.13.0 已接入 ES8311/ES7210 音频基础链路，机器侧初始化与 peak 读数通过，等待人工听感/说话确认。

| 外设 | 器件 | 标记 | 状态 |
|---|---|---|---|
| Flash 闪存 | GD25Q256 / 32MB | `[OK]` | ✅ 实机验证通过 (`esptool flash_id` 识别 `0xc84019` 32MB，`test_flash()` 跑通 32.0MB) |
| PSRAM 伪静态内存 | ESP32-S3R8 (8MB OPI) | `[OK]` | ✅ 实机验证通过 (`test_psram()` 跑通 `8386295 B (8.0MB) rw1023KB OK` 伪随机逐字节比对全对) |
| USB 串口 | USB-Serial-JTAG CDC | `[OK]` | ✅ 实机验证通过 (HWCDC 通讯正常，日志实时捕获) |
| 共享 I2C 总线 | SDA15 / SCL14 | `[OK]` | ✅ 实机验证通过 (预扫与开轨后扫均响应 6 个器件: 0x18, 0x34, 0x38, 0x40, 0x51, 0x6B) |
| PMIC 电源管理 | AXP2101 I2C (0x34) | `[OK]` | ✅ 实机验证通过 (Chip ID 0x4A, VBUS 5035mV 5V检测通过, 5通道 ADC 及开轨成功) |
| 触摸屏 | FT3168 I2C (0x38) | `[OK]` | ✅ 实机验证通过 (`DeviceID@0xA0=0x03`，串口 `[tp] DOWN/UP` 正常；坐标跟手、左小右大/上小下大，TP_INT 触摸低电平/状态变化已观察确认) |
| 六轴 IMU | QMI8658C I2C (0x6B) | `[OK]` | ✅ v0.10.0 实机验证通过 (`WHO_AM_I@0x00=0x05`, rev `0x7C`, 静止 `accel=1037mg`, raw `2241,1064,-3421`)；IMU_INT(GPIO21) 与轴向/屏幕方向对应仍未测 |
| RTC 时钟 | PCF85063ATL I2C (0x51) | `[REF]` | ⚠️ v0.11.0 实机日志 `[WARN] RTC 17:09:45 d08 m01 y00 +1s os1 ramOK`；数据路径、秒跳变与 RAM byte 写读 OK，但 OS=1，授时准确性/掉电保持未通过 |
| TF 卡槽 | 1-bit SDMMC | `[OK]` | ✅ v0.12.0 插卡实机通过：`[PASS] SD SDHC 29818MB rwOK`；`CLK2/CMD1/D0:3` 升 `[OK]`，官方示例定义 `SDMMC_CS=17` 但 SD_MMC 路径未使用 |
| 音频 Codec | ES8311 I2C + I2S | `[REF]` | ⚠️ v0.13.0 实机 ES8311 `id8311` 与 I2S 初始化通过，`Audio` 播放 1kHz 后报 WARN，待听感确认 |
| 麦克风 ADC | ES7210 I2C + I2S | `[REF]` | ⚠️ v0.13.0 实机 ES7210 初始化通过，`Mic peak7368`，待说话/轻敲确认 peak 随声音变化 |
| AMOLED 显示 | CO5300 410x502 QSPI | `[OK]` | ✅ 实机验证通过 (Arduino_GFX + CO5300 驱动 20MHz QSPI，5组校准图案成功运行；v0.9.0 自检屏使用圆角手表屏诊断仪表盘与动态 inset) |
| 功放与扬声器 | NS4150B | `[REF]` | ✅ 原理图 PA_CTRL (GPIO46) |
| 按键 | BOOT / Key1 | `[REF]` | ✅ 原理图 Key1 (GPIO0) |
| 电源按键/控制 | PWR Key / SYS_OUT | `[REF]` | ✅ 原理图 (GPIO10) 关联 AXP2101 / PWR |

`bsp_caps.h` 里 `BSP_HAS_DISPLAY=1`、`BSP_HAS_TOUCH=1` 表示对应 `bsp_*` 接口已经存在；draft 阶段的 `[REF]` 引脚/寄存器仍要等实机日志与肉眼判读后才能升级 `[OK]`。Touch 已在 2026-08-11 按该规则升级。

## 4 项优先取证关键结论

1. **QSPI 时钟频率**：官方 Demo 中使用默认 `Arduino_ESP32QSPI` 总线配置，未显式传参设置 Clock 频率。目前记录为已知缺口，不凭空推测。
2. **AMOLED 驱动 IC 与初始化**：驱动芯片为 **CO5300**（QSPI 总线，分辨率 410x502，offset_x=22, offset_y=0）。核心初始化命令表已抄录在 `SOURCES.md` §4.2。
3. **触摸控制器型号**：控制器确定为 **FT3168**（I2C 地址 0x38），v0.6.0 起 `bsp_caps.h` 中 `BSP_HAS_TOUCH=1`。v0.7.0 已实机确认坐标跟手、方向正常、TP_INT 触摸低电平/状态变化。
4. **PMIC 电源管理与电池检测**：电源芯片为 **AXP2101**（I2C 地址 0x34），电池电压测量完全依赖 AXP2101 内部 14-bit ADC，**绝对不要套用 0.85 板的 GPIO 分压系数 (×3.0)**。

## 拿到实物后怎么验证

1. **AMOLED 屏点亮**：由于 AMOLED 无独立背光 (BSP_HAS_BACKLIGHT=0)，不亮时先检查 AXP2101 是否给屏供电，以及 CO5300 初始化序列 `0x11` (SLPOUT) 与 `0x29` (DISPON) 是否正常执行。5 组彩色判读图案只作为诊断入口保留，正常启动通过 `BSP_DISPLAY_BOOT_CALIBRATION=0` 关闭，避免留屏在 RGB 闪烁/品红横条。
2. **触摸屏测试**：v0.7.0 已通过；后续回归时读取 `Touch` / `TpInt` 自检行，用手指划过屏幕，确认屏幕青色点跟随手指、串口出现 `[tp] DOWN/UP`，并观察 TP_INT (GPIO38) 在触摸时出现低脉冲/状态变化。
3. **AMOLED 可视安全区**：实机观察确认屏幕四角为圆弧倒角，裸坐标 0,0 附近文字会被裁切；v0.9.0 自检屏改为居中诊断仪表盘，并按 y 位置动态增加左右 inset，避免把长文本放在四角。触摸点仍按原始坐标绘制，避免污染坐标判据。
4. **AXP2101 读数验证**：通过 I2C 开启 AXP2101 的 ADC 功能，读取 VBUS / VBAT / SYS 电压，对比万用表实测值。
5. **IMU 测试**：v0.10.0 已通过；实机日志为 `WHO_AM_I@0x00=0x05`、rev `0x7C`、静止 `accel=1037mg`、raw `2241,1064,-3421`。IMU_INT(GPIO21) 与轴向/屏幕方向对应仍未测。
6. **RTC 测试**：v0.11.0 起读取 PCF85063 秒/分/时/日/月/年 BCD 寄存器，两次读数确认秒计数前进，并对 RAM byte 做写读恢复。实机已确认 `+1s` 与 `ramOK`，但 OS=1，因此只证明 RTC 数据路径存在，不证明当前时间可信；RTC 授时准确性、掉电保持与 RTC_INT(GPIO39) 仍未测。
7. **TF 卡测试**：v0.12.0 起按官方示例走 1-bit SDMMC，挂载成功后写/读/删 `/amoled206_bsp_rw.txt`；插卡实机已通过 `SDHC 29818MB rwOK`。
8. **音频验证**：按原理图对应 GPIO 进行 codec、I2S 与功放/麦克风测试。
9. **TP_INT 测试**：v0.13.0 起 `TpInt` 自检会在约 0.9 秒窗口内采样 GPIO38，报告 `low/edge`；若在该窗口内触摸，计数应增加。运行中也可观察 `[tp] DOWN/UP ... int=` 与屏幕底部 `TP ... i0/i1`。

每确认一项，把 `bsp_pins.h` 对应行的 `[REF]` 改成 `[OK]` 并回填本表和 CHANGELOG。
