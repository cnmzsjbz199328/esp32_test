# 板级支持包能力与状态总表

> 本表**没有独立真值**，每一列都是 `boards/<id>/bsp_caps.h` 的转录。
> 与 `bsp_caps.h` 不一致时以后者为准，并回来改本表。
> 能力列 ✅ 的含义是「有此外设 **且 `bsp_*` 接口已实现**」，**不代表实机验证过** ——
> 验证状态看最后一列，以及各板 `docs/hardware_config.md` 的验证总表。

| 板级 ID | 板级名称 | 当前版本 | 成熟度 | 显示 | 触摸 | 背光 | 音频 | SD | 姿态 | 验证状态 |
|---|---|---|---|:--:|:--:|:--:|:--:|:--:|:--:|---|
| `lcd_085` | ESP32-S3-LCD-0.85 | v0.12.0 | draft | ✅ | ❌ | ✅ | ✅ | ✅ | ❌ | 参数经六次实机验证；基线已回归（10 PASS / 1 WARN，WARN 为 SD 未插卡，非固件回归）；v0.12.0 新增 Settings 启动器 + BLE 遥控 + Motion Lights（消费对端转发的 `input.imu`，本板自身无物理 IMU，姿态列仍为 ❌）；BLE v0.4 回归 PASS |
| `touch_lcd_154` | ESP32-S3-Touch-LCD-1.54 | v0.23.0 | draft | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | v0.23.0 新增 Settings 启动器 + BLE 遥控，吸收既有重力小球判读工具为 Home 入口；10 PASS / 4 WARN / 0 FAIL，BLE v0.4 回归 PASS（过程中修复了 `state.get` 载荷超 256B notify 限制导致的回归卡死）；阶段 2 中 REC/BL/GYRO/ROT/PWR 实机通过，GEST 双击 0x0B 未检出；⚠️ IMU_INT(IO6) 实机零沿、已停止追查；⚠️ 电池两个数已永久搁置，因此本板不会进 verified |
| `epaper_154` | ESP32-S3-ePaper-1.54 | v0.9.0 | draft | ✅ | ❌ | ❌ | ❌ | ❌ | ❌ | v0.9.0 新增 Settings 启动器 + BLE 遥控（离散翻页、无 IMU/灯效应用），13 PASS / 4 WARN / 0 FAIL，BLE v0.4 回归 PASS；`bsp_ui_flush()` 全程仅两次（开始连接/结果落定），未回归此前的 watchdog 饥饿问题；冷启动到 BLE 广播仍需 ~65-70s（多个人工判读等待窗口，既有行为未改）；引脚表无一 `[OK]`，`BSP_EPD_VISIBLE_SMOKE_TEST` 仍是本板唯一人工目视校准入口 |
| `amoled_206` | ESP32-S3-Touch-AMOLED-2.06 | v0.15.1 | draft | ✅ | ✅ | ⚠️ | ✅ | ✅ | ✅ | 实物已接入 (COM13 / MAC: 28:84:85:90:bf:ac)；基础外设功能测试已完成：Flash (32MB), PSRAM (8MB OPI rwOK), USB, WiFi, I2C 预扫/开轨扫 6 器件 (18, 34, 38, 40, 51, 6B), PMIC AXP2101 (ID 0x4A, VBUS 5.0V), AMOLED/CO5300 点亮，FT3168 Touch `DeviceID=0x03`、坐标跟手/方向正常、TP_INT 触摸低电平/状态变化已确认，QMI8658C IMU `WHO_AM_I=0x05`、rev `0x7C`、静止 1g 已 PASS，PCF85063 RTC `+2s` 与 `ramOK` 已确认但 OS=1，1-bit SDMMC `SDHC 29818MB rwOK`，ES8311 三音阶/1kHz 可闻，ES7210 对麦说话/敲击 `MIC peak` 明显变化；v0.15.1 冻结 `WATER LEVEL` 动态小球残影/撕裂为已知显示动效问题，不阻塞基础功能验收 |
| `geek` | ESP32-S3-GEEK | v0.7.1 | draft | ✅ | ❌ | ❌ | ❌ | ❌ | ❌ | v0.6.3 定死 LCD 几何（`OFFSET_X` 52→53，实测 raw x[40,279] y[53,187]=240x135）；v0.7.0 新增 Settings 启动器 + BLE 遥控（generic-parts-only：WiFi + About，无 Volume/Brightness/IMU/demo app，本地 BOOT 键保留既有校准/探针职责不做导航），9 PASS / 3 WARN / 0 FAIL，BLE v0.4 回归 PASS；确认新启动器未顶掉 `geek_probe_poll()`（本板唯一的可视边界验证工具）；v0.7.1 补上屏上文字（手写 5x7 点阵字库，纯加法建在 `lcd_pixel()` 之上，不碰几何表），用户实机确认菜单文字清晰可读；⚠️ 排针三根仍是 `[REF]`；UART/I2C/ADC 暂缓 |

> **v0.15.0 顺带修正了两处版本号漂移**：`lcd_085` 记的是 v0.10.1（实际 v0.11.0）、
> `touch_lcd_154` 记的是 v0.11.1（实际 v0.13.0）。
> 本表开头那句「与 `bsp_caps.h` 不一致时以后者为准，**并回来改本表**」，
> 前半句一直被遵守，后半句漏了两次 —— 而这正是本表存在的意义所在。

`touch_lcd_154` 的 v0.17.0 曾短暂处于「两半各自验过、合起来没验过」的状态：
触摸线（v0.14.0）与姿态线（v0.15.0/v0.16.0）并行开发，各自的实机日志跑的都是
**12 项**自检 —— 触摸那轮没有 IMU，姿态那轮没有 Touch/TpInt。合并后是 **13 项**，
那是第三份固件，前两份的日志都不是它的证据。**该缺口已由 v0.18.0 的回归关闭**
（9 PASS / 4 WARN / 0 FAIL，两条路径推出的期望值一致）。

⚠️ 但**回归通过不等于全部验过，因为自检并不覆盖所有维度。**
IMU 三轴与屏幕坐标的**方向对应**就是一例：静止模长是方向无关的标量，
三轴接反、某轴符号反、x 与 y 对调，它照样报 ~1000mg、照样 PASS ——
**自检对这一维在结构上就是失明的**，于是它一路绿了三个版本而方向从没被碰过。

该项已由 v0.18.2 单独确认（重力小球，需人判读，两轮一破一立：
v0.18.1 证伪旧符号假设、v0.18.2 复验新公式），
见 `boards/touch_lcd_154/docs/hardware_config.md` 第 10 项。
**判据的强度不能推广到它没覆盖的维度上。**

**「姿态」列**是 v0.15.0 新增的，对应新增的 `BSP_HAS_IMU` 能力宏。
`amoled_206` 这一列是 ❌ 而不是 ✅，与它的触摸列同一个理由：原理图上确有
QMI8658（`BSP_PIN_IMU_INT1` = IO21 已 `[REF]`），但那块板目录下没有任何
`bsp_imu_*` 实现，连 `BSP_HAS_IMU` 这个宏都没声明。**取证到了型号，不等于有了支持。**

`touch_lcd_154` 的触摸列 v0.14.0 由 ❌ 改为 ✅：`touch.cpp` 实现了 CST816S 驱动，
「有外设 + 接口已实现」两个条件都满足了。此前它是 ❌ 长达十个版本 ——
0x15 上一直确有芯片，但**有外设不等于有支持**。

这一格的 ✅ 背后有实机判读：**四角按压确认坐标映射无交换、无镜像、无偏移**
（2026-08-07）。但**芯片身份仍未证** —— `ChipID@0xA7` 实机读到 0xB6，
可寄存器声明书没印出期望值，判不了它是不是 CST816S，与 ES7210/QMI8658 同类。
详见 `boards/touch_lcd_154/docs/hardware_config.md` 的「触摸的三层」小表。

`amoled_206` 的触摸列在 v0.3.0 曾由 ✅ 改为 ❌：FT3168 (0x38) 与四个引脚都已由原理图
与官方示例互证，但当时本板目录下只有 `board.cpp`，没有任何 `bsp_touch_*` 实现。
v0.6.0 重新置为 ✅，原因是 `touch.cpp/.h` 已补入最小轮询接口；v0.7.0 再用实机日志和肉眼观察确认
`DeviceID=0x03`、坐标跟手/方向正常、TP_INT 触摸低电平/状态变化，触摸相关引脚和地址/DeviceID 才升级为 `[OK]`。

`geek` 的背光与 SD 两列 v0.3.0 由 ✅ 改为 ❌，同一个理由：`LCD_BL`(GPIO7) 与 TF 卡座
在原理图上都在，引脚也都登记好了，但 `board.cpp` 整片是空桩，
`bsp_backlight*` / `bsp_sd_*` 一个都没有。

以上三处此前都是人写人核，连错三次。v0.3.0 起由 `check_status_sync.py` 的 R6
机器把关：`BSP_HAS_X=1` ⇒ `boards/<id>/` 下必须有对应的 `bsp_x_*` 定义。
R6 不检查符号是不是空桩 —— `geek` / `epaper_154` 的显示列仍是 ✅ 而 `bsp_ui_*` 全是 `{}`。

⚠️ **R6 只认 `CAP_IMPL` 表里登记过的宏。** 新增一个能力宏而不去
`tools/check_status_sync.py` 加一行，R6 对它完全失明 —— 而失明的表现是
**门禁通过**，不是报错。v0.15.0 新增 `BSP_HAS_IMU` 时同步登记了
`'BSP_HAS_IMU': 'bsp_imu_'`，这一步不是可选的。

**取证到了型号，不等于有了支持。**
