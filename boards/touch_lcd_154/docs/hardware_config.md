# ESP32-S3-Touch-LCD-1.54 硬件说明

参数来源与撤回记录见 [SOURCES.md](SOURCES.md)。本文件只记录**外设验证状态**。

## 外设验证总表

最近一次实机验证：**2026-08-06，COM10，v0.3.0**（工具链 espressif32@7.0.1 + LovyanGFX 1.2.26）

| 外设 | 器件 | 标记 | 实机验证 |
|---|---|---|---|
| LCD | ST7789 240x240 SPI | `[OK]` | ✅ 标定图正确：边框贴满四边、无平移、无反色、RGB 顺序正确 |
| 背光 | GPIO46，高电平点亮 | `[OK]` | ✅ 屏幕亮起；PWM 调光未测 |
| I2C 总线 | GPIO42/41 @400k | `[OK]` | ✅ 扫到 4 个地址：18 / 40 / 6A / 6B |
| 器件身份 | 疑似 ES8311/ES7210/QMI8658 | — | ❌ **未证**，没读任何 chip-id |
| 触摸 | CST816 | `[REF]` | ❌ 0x15 无应答；驱动未实现 |
| 按键 | BOOT/KEY/PWR = 0/5/4 | `[REF]` | ⚠️ 空闲为高（`idle B1 K1 P1`），**逐个按下未测** |
| PSRAM | 8MB 堆叠 | — | ✅ 自检报 8388623 B (8.0MB) |
| Flash | 16MB 外置 | — | ✅ 自检报 16.0MB |
| WiFi | ESP32-S3 内置 | — | ✅ 扫到 5 个 AP，RSSI -39 |
| 音频 / SD | 未知 | — | ❌ 引脚未取证，能力宏维持 0 |

显示链路已完全可信；触摸与音频仍是空白。`bsp_caps.h` 维持 `maturity = draft`
—— verified 的准入条件要求引脚**全部**为 `[OK]`，按键与触摸还不是。

## 实机验证怎么做

当前板级自检共 7 项：PSRAM / Flash / LCD / I2C / Touch / WiFi / Btn，
末行是 `N PASS / M WARN / K FAIL`。

⚠️ **自检结果只出现在屏幕上，不走串口。** `bsp_selftest_report()` 经 `bsp_ui_printf()` 输出，
而本板（与 0.85 板一样）的 `bsp_ui_printf()` 只写 LCD。串口（115200）唯一会打印的是
`setup()` 里那句 `Serial.println(bsp_version_string())` 的版本行。
所以**串口有版本行、屏幕却全黑，就是显示链路的问题**，与固件是否跑起来无关。

判读顺序：

1. **屏幕是否点亮**。全黑 → 背光引脚（GPIO46）或高低有效性错了。
2. **标定图**（开机后显示 3 秒）：四色边框贴四边、白色十字居中、左上角白方块。
   - 边框有一侧被切掉或整体平移 → `BSP_LCD_OFFSET_X/Y` 要标定。
   - 红蓝互换 → `BSP_LCD_RGB_ORDER` 改 `true`。
   - 整屏反色 → `BSP_LCD_INVERT` 改 `false`。
   - 花屏/雪花 → 先把 `BSP_LCD_SPI_FREQ` 降到 20MHz 试。
3. **Btn 项**：空闲应为 `idle B1 K1 P1`。若某位是 0，说明该 GPIO 不是按键 ——
   这同时也是「GPIO4/5 到底是按键还是别的」的验证。
4. **Touch 项**：现在恒为 WARN（驱动未实现）。看扫到的地址列表，
   扫到什么先记进 SOURCES.md §3 再写驱动。

每确认一项，把 `bsp_pins.h` 对应行的 `[REF]` 改成 `[OK]` 并回填本表和 CHANGELOG。
