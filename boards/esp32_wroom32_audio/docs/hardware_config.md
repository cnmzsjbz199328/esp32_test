# ESP32-WROOM-32 Audio Bridge 硬件说明

参数来源与撤回记录见 [SOURCES.md](SOURCES.md)。本文件只记录**外设验证状态**。

本板不是 Waveshare 成品板，没有官方 wiki/原理图可取证——它是一颗普通
ESP32-WROOM-32 模组（经典 ESP32-D0WD-V3），用户用 esptool 读出以下事实，
尚未有仓库固件在其上跑过完整自检。

## 已知事实（esptool，用户提供，2026-08-13）

| 项 | 值 |
|---|---|
| Chip | ESP32-D0WD-V3 (revision v3.1) |
| Features | WiFi, BT (Classic), Dual Core, 240MHz |
| Crystal | 40MHz |
| USB-Serial 芯片 | CH340 |
| Port | COM14 |
| MAC | 20:9b:a9:73:fa:30 |

## 待确认

| 项 | 状态 |
|---|---|
| Flash 容量 | 待固件 `ESP.getFlashChipSize()` 实测 |
| 板载 LED GPIO | `bsp_pins.h` 暂标 GPIO2（[DOC] 通行约定），待上电实测 |
| BOOT/EN 按键行为 | 待实测 |
| PSRAM | 未知，多数 WROOM-32 无 PSRAM，`bsp_caps.h` 未声明 `BOARD_HAS_PSRAM` |
| 供电稳定性 | 未测 |
| 模组丝印 | 未核实是否确为 ESP32-WROOM-32 |

## 本板与其余五块板的差异

- 唯一的经典 ESP32（非 S3），共享 `[common_esp32]` 而不是 `[common]`
  （不能带 S3 专属的 `-DARDUINO_USB_MODE=1 -DARDUINO_USB_CDC_ON_BOOT=1`）。
- 无屏，`BSP_HAS_DISPLAY=0`，`bsp_ui_*` 全部转发串口。
- 价值在 Classic Bluetooth（SPP + A2DP Source），本轮只验证蓝牙栈能否初始化，
  不做实际配对/播放——那需要真实蓝牙音箱在场逐轮判读，留到下一轮任务。

## 拿到实物后怎么验证

1. 编译烧录 `pio run -e esp32_wroom32_audio --target upload --target monitor`。
2. 看串口心跳与 `bsp_version_string()` 开机行。
3. 看板载 LED 是否随 500ms 周期闪烁——不闪就说明 GPIO2 不对，改
   `bsp_pins.h` 的 `BSP_PIN_LED` 重试常见候选（GPIO2 / GPIO4 / 无板载 LED）。
4. 看自检汇总行 `N PASS / M WARN / K FAIL`，重点看 `Chip`（型号/主频是否与
   esptool 报告一致）、`Flash`、`WiFi`（能否扫到 AP）、`BT-Classic`（蓝牙栈
   能否 `begin()`）。
5. 每次上电测试都追加一条到 [bringup_log.md](bringup_log.md)。

当前 `board.cpp` 只有 BOOT 按键、板载 LED、串口 UI 转发；`selftest.cpp`
覆盖 Chip 身份、Flash、BOOT、LED（占位）、WiFi 扫描、Classic BT 栈可用性。
Classic BT SPP/A2DP 收发、UART 命令协议均未实现。
