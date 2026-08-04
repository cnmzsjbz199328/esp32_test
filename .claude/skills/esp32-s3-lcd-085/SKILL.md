---
name: esp32-s3-lcd-085
description: Waveshare ESP32-S3-LCD-0.85 开发板的板级约定。当任务涉及本板的引脚、GC9107 显示屏、音频(ES8311/ES7210)、SD 卡、电池/电源锁存、PlatformIO 构建配置，或出现屏幕花屏/偏移/反色、PSRAM 分配失败、串口无输出等症状时使用。
---

# Waveshare ESP32-S3-LCD-0.85 板级约定

这是一层薄壳。**真正的内容在代码里**，本文件只负责告诉你去哪找、以及哪些坑已经踩过了。

## 唯一真值来源

| 要什么 | 去哪拿 |
|---|---|
| 引脚号、面板几何、I2C 地址 | `lib/bsp/bsp_pins.h` ← **代码里 include 它，不要手抄** |
| 为什么是这个值、标定过程 | `docs/hardware_config.md` |
| 现成的初始化函数 | `lib/bsp/bsp_board.h`、`lib/bsp/bsp_display.h` |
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

## 当前未解决的阻塞点

- **I2S_DIN（录音数据线）引脚未知** —— 官方 Arduino 示例只演示放音。
  要做麦克风必须先查官方仓库 `hardware/` 里的原理图。ES7210 本身已确认在线(0x40)。
- **电池 ADC 分压系数是假设值 3.0** —— 需万用表实测电池电压反算，否则电量显示不可信。
- **WS2812B 数量存疑** —— 官方示例写 `NUM_LEDS 8`，可能来自别的板型。
