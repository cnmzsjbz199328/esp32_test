# ESP32-S3-GEEK 硬件说明

参数来源与撤回记录见 [SOURCES.md](SOURCES.md)。本文件只记录**外设验证状态**。

## 外设验证总表

最近一次实机验证：**2026-08-07，实物 GEEK，COM11，MAC 8c:fd:49:93:77:f0。**

下表的 `[OK]` 只表示本仓库固件已经在这块实物上跑通过；`[REF]` / `[DOC]`
仍表示只来自资料取证。UART/I2C/ADC 需要外接短接线或模块，当前按用户决定暂缓。

| 外设 | 器件 | 标记 | 状态 |
|---|---|---|---|
| LCD 引脚 | ST7789(P3) SPI | `[OK]` | 实物点亮，BOOT 可重画校准图；最终可视写入窗口实测为 `CASET 0..319 / RASET 0..239` + `MADCTL 0x70` |
| LCD 几何 | visible 320x240 under MADCTL 0x70 | `[OK]` | RAW swapped 模式满屏无黑带；资料中的 135x240/offset(52,40) 不可直接作为 BSP 可视坐标窗口 |
| 背光 | GPIO7 经 SS8050，PWM 可调 | `[OK]` | `ledcWrite(..., 140)` 实物可见点亮；亮度阶梯未细测 |
| TF 卡 | SPI 模式，HSPI | `[OK]` | 实物 `SDHC 29827MB rwOK`，完成小文件写入/读取 |
| I2C 排针 | GPIO16/17 | `[DOC]` | 暂缓；当前未接已知 I2C 目标，扫描为空 |
| UART 排针 | GPIO43/44 | `[DOC]` | 暂缓；当前只插杜邦线，未形成 TX/RX loopback，continuity 为 OPEN |
| GPIO 排针 | GPIO13/14/6 | `[OK]` | 7 个对外引脚 GPIO 级输出读回均 OK；GPIO6 ADC 能读到近 0V 和悬空/外部电平变化 |
| 按键 | 仅 BOOT，GPIO0 | `[OK]` | 实物确认 `[btn] BOOT DOWN/UP`，并可触发 LCD/外接接口重测 |
| 电源 | USB VBUS → ME6217C33M5G LDO | — | ✅ 原理图证实：无电池、无充电、无锁存 |
| Flash | W25Q128（16MB） | `[OK]` | esptool `flash_id` 与固件 `ESP.getFlashChipSize()` 均确认 16MB |
| PSRAM | 2MB 片内（ESP32-S3R2） | `[OK]` | esptool 与固件均确认 2MB PSRAM |
| 音频 / RGB / 触摸 | 无 | — | ✅ 原理图上不存在这些器件 |

当前 `board.cpp` 已具备基础 LCD/背光/BOOT/串口 UI 支持；`selftest.cpp` 已覆盖
Flash、PSRAM、USB CDC、LCD、SD 读写、BOOT、GPIO readback、ADC、I2C 扫描、UART loopback 与 Wi-Fi 扫描。
UART/I2C/ADC 的外部条件测试暂缓，不作为 FAIL 处理。

## 拿到实物后怎么验证

本板与 0.85 / 1.54 的差异决定了判读顺序不同，逐条列在下面。

1. **屏幕是否点亮**。全黑 → 背光 GPIO7。本板背光经 SS8050 三极管驱动，
   与 0.85/1.54 的直驱不同，**高低有效性必须实测**，不要照抄别的板。
   示例的初值是 `analogWrite(7, 140)`，即约半亮。

2. **标定图 —— 本板最可能出错的一项**。屏是 135x240 而 GRAM 是 240x320，
   必须加偏移。判读：
   - 图案整体平移 / 一侧被切 → `BSP_LCD_OFFSET_X`(52) / `BSP_LCD_OFFSET_Y`(40) 不对。
   - 长宽方向整个反了 → `BSP_LCD_MADCTL`(0x70) 与偏移的组合不匹配。
     **这两者必须一起改**：MADCTL 换了旋转方向，52 和 40 也要跟着对调。
   - 整屏反色 → `BSP_LCD_INVERT` 改 false（示例发的是 0x21 INVON）。
   - 花屏 → 示例没有显式设置 SPI 频率，用的是 Arduino 默认值。
     本仓库因此**没有定义** `BSP_LCD_SPI_FREQ`；要定义就从 20MHz 起步往上试。

3. **TF 卡**：本板是 **SPI 模式**（CS34/SCK36/MOSI35/MISO37），不是 0.85 的 SDIO。
   必须用独立的 `SPIClass(HSPI)`，与 LCD 的 FSPI 分开。
   两条总线共用一个 host 会表现为「LCD 正常但卡挂不上」或反之。

4. **排针方向**：I2C 的 SDA/SCL 归属只有外壳丝印一个来源。
   接一个已知地址的 I2C 器件扫一遍，扫不到就把 16/17 对调再扫 ——
   这是本板唯一能用软件证伪丝印的项。

5. **GPIO13 冲突实测**：若要用排针 GP13，先确认 `SPI.begin()` 是否被无参调用。
   症状是「GP13 上的信号被 SPI 时序干扰」，而不是任何报错。

6. **本板没有的东西不要去测**：无电池、无充电检测、无电源锁存、无音频、无 RGB LED、
   无触摸。原理图上这些器件根本不存在，`bsp_caps.h` 已全部置 0。

每确认一项，把 `bsp_pins.h` 对应行的 `[REF]`/`[DOC]` 改成 `[OK]` 并回填本表和 CHANGELOG。
