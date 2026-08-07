# ESP32-S3-ePaper-1.54 硬件说明

参数来源与撤回记录见 [SOURCES.md](SOURCES.md)。本文件只记录**外设验证状态**。

## 外设验证总表

最近一次实机验证：**2026-08-07，v0.5.0 I2C 电源/复位/频率探针，4 PASS / 1 WARN / 1 FAIL。**

下表的 `[REF]` 项仍只表示「原理图/数据手册官方一手来源已核对」，**不等于实机跑通过**。
Flash/PSRAM 已有首轮实机证据；I2C 在 `VBAT off + 100kHz`、`VBAT on + 100kHz`、`VBAT on + 400kHz` 三组下仍全 miss；引脚表仍一个 `[OK]` 都没有，`maturity` 维持 `draft`。

| 外设 | 器件 | 标记 | 状态 |
|---|---|---|---|
| EPD 引脚 | 1.54" 黑白 Eink (SSD1681) | `[REF]` | ✅ 原理图 U8 IO 映射表确认 (BUSY8/RST9/DC10/CS11/CLK12/DIN13/PWR_EN6) |
| EPD 极性/对齐 | BUSY 高有效 / 局刷 8px 对齐 | `[REF]` | ✅ Datasheet 明确 BUSY High=Busy, 0x44 寄存器以 1 字节为单位 |
| 触摸屏 | EPD TP (I2C) | `[REF]` | ✅ 原理图确认 SDA47/SCL48, RST7/INT21 |
| RTC | PCF85063 (I2C) | `[REF]` | ✅ 原理图确认 SDA47/SCL48, INT5 |
| 温湿度 | SHTC3 (I2C) | `[REF]` | ✅ 原理图确认 SDA47/SCL48 |
| SD 卡 | SPI/SDIO 卡座 | `[REF]` | ⚠️ 原理图确认 CLK39/MISO40/MOSI41，CS 未选通/存疑 |
| 音频 | ES8311 I2S Codec + PA | `[REF]` | ✅ 原理图确认 MCLK14/SCLK15/ASDOUT16/LRCK38/DSDIN45, PA_EN42/PA_CTRL46 |
| 按键 | 仅 BOOT，GPIO0 | `[REF]` | ✅ 原理图确认 BOOT0 (IO0) |
| 电源/电池 | 锂电池充电 + ADC 检测 | `[REF]` | ⚠️ 原理图确认 BAT_ADC4/BAT_Control17/BAT_KEY18，阻值未标定 |
| Flash | ESP32-S3-PICO-1-N8R8 | — | ✅ `esptool flash_id` 确认 Embedded Flash 8MB；自检读出 8.0MB |
| PSRAM | ESP32-S3-PICO-1-N8R8 | — | ✅ `esptool flash_id` 确认 Embedded PSRAM 8MB；自检读写 1023KB 通过 |

⚠️ 上表的 `[REF]` 说的是**引脚已取证**，与能力宏是两回事。`bsp_caps.h` 里
`BSP_HAS_DISPLAY=1`，而 `BSP_HAS_TOUCH` / `BSP_HAS_AUDIO_OUT` / `BSP_HAS_SDCARD` /
`BSP_HAS_BATTERY` **全部为 `0`**：能力宏 =1 的含义是「有此外设**且 `bsp_*` 接口已实现**」
（VERSIONING.md §2.1），本板这四项目前只有引脚，没有任何实现。

> 本节此前写着这四个宏「=1」并解释成「有外设 + 引脚已取证」—— 那是对能力宏语义的
> 误述，且与 `bsp_caps.h` 的实际取值不符。v0.2.1 已改正，见 CHANGELOG。
> 参照 BOARD_MATRIX.md 给 `touch_lcd_154` 触摸列写的那条脚注：**有外设不等于有支持。**

## 拿到实物后怎么验证

1. **墨水屏 BUSY 状态等待**：
   - 验证 BUSY (IO8) 电平：空闲为 Low，刷新中为 High。
   - 刷屏超时或卡死首查 BUSY 极性是否被错误反转。

2. **墨水屏 3.3V 电源开关 (EPD3V3_EN)**：
   - IO6 需拉高使能 EPD 供电 LDO，刷新前确保 IO6 为高电平。

3. **局刷区域 8 像素对齐**：
   - 局刷 Window X 轴坐标需按 8 字节/8 像素向下对齐，检查 `ui.cpp` 的 `bsp_ui_status()` 逻辑。

4. **I2C 挂载扫描 (SDA 47 / SCL 48)**：
   - 扫 0x68 (PCF85063)、0x70 (SHTC3) 及 触摸 IC 地址，验证 I2C 总线工作正常。

5. **电池 ADC 采样标定**：
   - 测量 IO17 控制脚拉高后 IO4 的 ADC 读数，推算实际分压阻值与电压映射关系。

每确认一项，把 `bsp_pins.h` 对应行的 `[REF]`/`[DOC]` 改成 `[OK]` 并回填本表和 CHANGELOG。
