---
name: esp32-s3-lcd-085
description: Waveshare ESP32-S3-LCD-0.85 开发板的板级约定。当任务涉及本板的引脚、GC9107 显示屏、音频(ES8311/ES7210)、SD 卡、电池/电源锁存、PlatformIO 构建配置，或出现屏幕花屏/偏移/反色、PSRAM 分配失败、串口无输出等症状时使用。
---

# Waveshare ESP32-S3-LCD-0.85 板级约定

这是一层薄壳。**真正的内容在代码里**，本文件只负责告诉你去哪找、以及哪些坑已经踩过了。

## 唯一真值来源

| 要什么 | 去哪拿 |
|---|---|
| 引脚号、面板几何、I2C 地址 | `boards/lcd_085/bsp_pins.h` ← **代码里 include 它，不要手抄** |
| 为什么是这个值、标定过程 | `boards/lcd_085/docs/hardware_config.md` |
| 现成的初始化函数 | `boards/lcd_085/display.h`、`boards/lcd_085/audio.h` |
| 外设通不通 | 烧 `bsp_selftest()`，见 `src/main.cpp` |

`bsp_pins.h` 每一项都带状态标记：`[OK]` 实机验证过、`[REF]` 抄自官方示例未实测、
`[DOC]` 仅来自文档最不可信。**用到 `[REF]`/`[DOC]` 项时要先验证再依赖**，
验证通过后把标记改成 `[OK]` 并同步 `docs/hardware_config.md` 的验证总表。

## 硬性规矩

1. **`bsp_board_init()` 必须是 `setup()` 第一句。** 它拉高电源锁存 GPIO2；
   晚了会在电池供电时直接断电（插着 USB 看不出来，拔了就死）。
2. **不要在应用代码里重复写 LCD 的 offset/invert。** 用 `bsp_display_init()`。
3. **不要手写 `lcd.writeCommand(0x36)` 改 MADCTL。** LovyanGFX 的
   `init()`/`setRotation()` 内部会调 `update_madctl()` 立刻覆盖它，是无效代码。
4. 改了 `platformio.ini` 的 flash/PSRAM 相关项后，跑一次自检确认没配坏。

## 已经踩过的坑（别再踩）

| 症状 | 原因 |
|---|---|
| 屏幕底部 1/4 雪花、画面上移 | `offset_y` 用了官方文档的 1；正确值是 **32** |
| 左边几列雪花、右边内容被切 | `offset_x` 用了官方文档的 2；正确值是 **0** |
| 颜色整体反相（红→洋红、绿→黄）| `cfg.invert=true`；GC9107 初始化表已是正常极性，应为 **false** |
| `malloc`/大缓冲区失败，PSRAM 是 0 | `platformio.ini` 少了 `board_build.arduino.memory_type = qio_opi` |
| 固件装不下 | 少了 `board_build.partitions = default_8MB.csv`（默认 app 区只有 1.3MB）|
| 串口完全没输出 | 本板无独立 UART 桥，必须 `-DARDUINO_USB_CDC_ON_BOOT=1` |
| 判断 PSRAM 用 `>= 8*1024*1024` 失败 | 实际可用 8386231 字节，阈值要放宽到 7MB |
| SD 卡怎么都初始化不了 | 它是 **SD_MMC 4-bit (SDIO)**，不是 SPI。文档写错了 |
| 按 KEY 触发的是 PWR 的功能（或反之）| 文档把两者写反了。实测 **KEY=GPIO4、PWR=GPIO5** |

官方文档给的 `offset (2,1)` 不是笔误，它是给官方 `Arduino_GC9107` 驱动的——
那个驱动 rotation=0 时下发 `MADCTL=MY|MX|BGR (0xC8)`，偏移从 GRAM 另一端反着数。
LovyanGFX 的 `getMadCtl(0)` 返回 `0x00`（不翻转），必须用正着数的值。
**遇到任何"抄官方参数却不对"的情况，先确认两边的 MADCTL 方向是否一致。**

## 显示偏移的标定方法

不要靠猜着试。用 `bsp_display_calibration_pattern()`：
每条边最外 4 个像素画成 红→绿→蓝→黄，看最外侧露出哪个颜色就知道被切了几像素
（红=0 正好、绿=1、蓝=2、黄=3）；出现彩色雪花说明该方向 offset 过大写到窗口外了。
**一次烧录读出四个方向的精确偏差**，换板或升级 LovyanGFX 后复验也用它。

## 常用命令

```bash
pio run                                    # 编译
pio run -t upload --upload-port COM7       # 烧录（COM 口以 pio device list 为准）
pio device monitor -p COM7 -b 115200       # 串口
```

无 RST 键，进 bootloader：按住 BOOT → 拔 USB → 插 USB → 松开 BOOT。

## 缺引脚时去哪找（重要）

**不要只看 Arduino 示例**，它是不完整的。官方仓库里这个路径才是全的：

```
example/ESP-IDF-5.5.1/01_factory/ESP32-S3-LCD-0.85/components/esp_bsp/
    bsp_codec.c          → I2S 全部引脚（含 DIN=11）、采样率、TDM 配置
    bsp_power_manager.c  → 电池 ADC/充电/使能引脚、分压系数、电量分档曲线
    bsp_led.h / bsp_sdcard.h / bsp_i2c.h
```

原理图（备用）：仓库 `hardware/schematics/ESP32-S3-LCD-0.85-Schematics.pdf`。

第三方驱动来源：ES8311 与 ES7210 的寄存器序列都出自 Espressif 的
`esp_codec_dev`（esp-adf 仓库 `components/esp_codec_dev/device/`，Apache-2.0）。

## 音频的硬约束

**ES7210（录音）和 ES8311（放音）共用 MCLK/BCLK/LRCK（GPIO 8/9/10）。**
所以两者必须跑在**同一个 I2S 端口的全双工模式**（`I2S_MODE_TX | I2S_MODE_RX`），
不能各占一个 I2S 端口——否则两个外设争抢同一组时钟引脚。
I2S 的安装统一由 `bsp_audio_init()` 负责，`bsp_mic_init()` 必须在它之后调用。

当前录音只启用 MIC1+MIC2（标准 I2S 立体声）。ES7210 选到 3 路及以上会自动
切 TDM 模式，届时 I2S 侧也要改成 TDM 时隙配置，两边必须一致。

## 剩余待办

- **SD 卡**未插卡验证过（引脚已配好，插卡跑自检即可）
- **充电检测 GPIO3** 需接电池且处于充电状态才能验证
- **BLE** 未单独测（与 WiFi 共用射频，WiFi 已通过）
