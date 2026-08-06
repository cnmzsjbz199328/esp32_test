# Waveshare ESP32-S3-LCD-0.85 硬件配置参考

> 官方文档：https://docs.waveshare.net/ESP32-S3-LCD-0.85  
> 官方 Demo：https://files.waveshare.net/wiki/ESP32-S3-LCD-0.85/ESP32-S3-LCD-0.85-Demo.zip  
> 官方仓库：https://github.com/waveshareteam/ESP32-S3-LCD-0.85  
> 资料来源档案：[`boards/lcd_085/docs/SOURCES.md`](SOURCES.md)  
> SKU：33878（中文版）/ 33877（英文版）

> 📌 **代码里取引脚请用 [`boards/lcd_085/bsp_pins.h`](../bsp_pins.h)，不要从本文档手抄。**
> 本文档解释"为什么是这个值"，`bsp_pins.h` 才是编译期的唯一真值来源。
> 验证方法：烧录 `bsp_selftest()`（见 `src/main.cpp`）。

---

## 芯片

| 项目 | 参数 |
|------|------|
| 主控 | ESP32-S3-PICO-1-N8R8 |
| 架构 | Xtensa® LX7 双核，240 MHz |
| SRAM | 512 KB 内置 + 8 MB 叠封 PSRAM |
| Flash | 8 MB 外置 SPI Flash |
| 无线 | 2.4 GHz Wi-Fi 802.11 b/g/n + Bluetooth 5 LE |
| USB | USB-Serial/JTAG（烧录 & 日志）|

---

## LCD 显示屏

| 项目 | 参数 |
|------|------|
| 尺寸 | 0.85 英寸 |
| 分辨率 | 128 × 128 像素（物理面板）|
| 驱动芯片 | GC9107 |
| 控制器 GRAM | **132 列 × 160 行**（GRAM 实际大于面板）|
| 接口 | 四线 SPI |
| 颜色格式 | RGB565（16 位）|
| IPS 面板 | 是，但 **LovyanGFX 下 `invert = false`**（见下）|

> ⚠️ **颜色反相**：LovyanGFX 的 `Panel_GC9107` 初始化表已经是正常极性，
> 再设 `cfg.invert = true` 会额外下发一次 `INVON`，导致颜色整体取反
> （红→洋红、绿→黄、蓝→黄、黑→白）。此板应设 `cfg.invert = false`。

### ✅ GRAM 偏移（实机标定，2026-08-04）

GC9107 的 GRAM 是 **132×160**，物理面板只有 **128×128**，面板的可视窗口在 GRAM 中的位置为：

| 方向 | 面板窗口在 GRAM 中的范围 | LovyanGFX 配置 |
|------|--------------------------|----------------|
| 列（X） | 第 **0 ~ 127** 列（靠 GRAM 起始端）| `offset_x = 0` |
| 行（Y） | 第 **32 ~ 159** 行（靠 GRAM 末尾端，160-128=32）| `offset_y = 32` |

> ❗ **官方文档/Demo 常见的 `offset_x=2, offset_y=1` 在 LovyanGFX 下是错的。**
> 那组数是给官方 `Arduino_GC9107` 驱动的 —— 它 rotation=0 时下发
> `MADCTL = MY|MX|BGR = 0xC8`（180° 翻转），偏移是从 GRAM 另一端反着数的。
> LovyanGFX 的 `Panel_GC9xxx::getMadCtl(0)` 返回 `0x00`（不翻转），
> 必须用上表这组"正着数"的值。
>
> 用 `2/1` 会同时出两个症状：**底部 32 行雪花**（160-128 那段没写到）+
> **左边 2 列雪花、右边 2 列被挤出屏幕**。
>
> ❌ **不要手写 `writeCommand(0x36)` 打补丁**：`lcd.init()` 和 `lcd.setRotation()`
> 内部都会调 `update_madctl()` 重新下发 0x36，手写值会被立刻覆盖，是无效代码。
>
> ✅ `offset_x=0 / offset_y=32` 在两个方向上都自洽：若日后需要 180° 显示，
> 用 `lcd.setRotation(2)`，库会自动算出 `colstart = 132-(128+0) = 4`、
> `rowstart = 160-(128+32) = 0`，无需再改这两个值。

---

## LCD SPI 引脚（来源：官方 Demo bsp_display.h & 04_gfx_helloworld.ino）

| 功能 | GPIO | 备注 |
|------|------|------|
| SCLK（SCK） | **38** | SPI 时钟 |
| MOSI（SDA） | **39** | SPI 数据输出 |
| MISO | N/C | 不需要（只写显示）|
| DC（D/CX） | **45** | 数据/命令选择 |
| RST（RESX） | **40** | 复位，低电平有效 |
| CS（CSX） | **21** | 片选，低电平有效 |
| BL（背光） | **46** | 高电平亮，直接 GPIO 控制 |

---

## SPI 时序参数

| 项目 | 参数 |
|------|------|
| SPI 主机 | SPI2_HOST（HSPI）|
| CPOL | 0（空闲低电平）|
| CPHA | 0（第一跳变沿采样）|
| SPI Mode | 0（CPOL=0, CPHA=0）|
| 最大写频率 | 40 MHz |
| 数据位序 | MSB First |

---

## 按键

| 按键 | GPIO | 触发方式 | 说明 |
|------|------|----------|------|
| BOOT | **0** | 低电平（INPUT_PULLUP）| 下载模式 / 自定义功能 |
| KEY（PLUS）| **4** | 低电平（INPUT_PULLUP）| 自定义功能 |
| PWR | **5** | 低电平（INPUT_PULLUP）| 电源控制 / 自定义功能 |

> ❗ **Waveshare 文档把 KEY 和 PWR 写反了**（文档称 KEY=5 / PWR=4）。
> 上表是用按键监视器逐个物理按下确认的结果（2026-08-04）。
> 三个键的引脚集合 {0, 4, 5} 是对的，只是后两个的对应关系反了——
> 这种错误在"按了没反应"时很难自己想到，务必以 `bsp_pins.h` 为准。

---

## 音频

| 芯片 | 功能 | I2C 地址 |
|------|------|----------|
| ES8311 | 音频编解码（放音）| **0x18** ✅ 扫描确认在线 |
| ES7210 | 四麦克风阵列编解码（录音）| **0x40** ✅ 扫描确认在线 |
| NS4150 | 音频功率放大器 | — |

### I2C（编解码器控制总线）

| 功能 | GPIO | 状态 |
|------|------|------|
| SDA | **42** | ✅ 已验证 |
| SCL | **41** | ✅ 已验证 |

### I2S（音频数据）

✅ **放音链路已实机验证出声**（2026-08-04，重构前的固件）。

> ⚠️ **v0.9.0 至 v0.9.1 之间，这条链路在代码上是断的。** 引脚没错、驱动没错，
> 但全仓库没有任何地方调用 `bsp_audio_init()`，`s_ready` 恒为 false ——
> 烧那几个版本的固件上去，开机不响、自检 `Audio`/`Mic` 两项必报 FAIL。
> v0.9.1 在 `src/main.cpp` 的 `setup()` 里补上了调用点。
> 下表的 ✅ 说的是**引脚值可信**，不是「当前固件能出声」，两者在这里分开过一次。

| 功能 | GPIO | 状态 |
|------|------|------|
| MCLK | 8 | ✅ |
| BCLK | 9 | ✅ |
| LRCK（WS）| 10 | ✅ |
| DOUT（放音，ESP32→编解码器）| 12 | ✅ |
| DIN（录音，编解码器→ESP32）| **11** | ✅ |
| PA_CTRL（NS4150 功放使能，高有效）| 7 | ✅ |

> ❗ **ES7210 与 ES8311 共用 MCLK/BCLK/LRCK（8/9/10）**，
> 所以录音和放音必须跑在**同一个 I2S 端口的全双工模式**
> （`I2S_MODE_MASTER | I2S_MODE_TX | I2S_MODE_RX`），不能各占一个端口，
> 否则两个外设会争抢同一组时钟引脚。
>
> `I2S_DIN=11` 来自官方 **ESP-IDF** 工程的 `bsp_codec.c`——
> Arduino 示例只演示放音，没有这个引脚，别只翻 Arduino 那边。
>
> 参数：采样率 16000 Hz，MCLK = 256×fs = 4.096 MHz。
> 录音当前启用 MIC1+MIC2（标准 I2S）；选到 3 路以上 ES7210 会切 TDM，
> 届时 I2S 侧也要同步改成 TDM 时隙。

---

## 存储

| 外设 | 接口 | 备注 |
|------|------|------|
| Micro SD 卡槽 | **SD_MMC 4-bit (SDIO)** | ❗不是 SPI！文档旧版写错了 |

✅ **已实机验证**：挂载成功，实测 SDHC 32GB（`type=3, size=29820MB`）。

| 功能 | GPIO |
|------|------|
| CLK | 16 |
| CMD | 15 |
| D0 / D1 / D2 / D3 | 17 / 18 / 13 / 14 |

用法：`SD_MMC.setPins(16, 15, 17, 18, 13, 14); SD_MMC.begin();`
（仓库里走 `bsp_sd_init()`，见 `boards/lcd_085/sdcard.h`。）

> 测试时若中途插卡，需重新上电（拔 USB 再插）后才会挂载。

---

## WS2812B RGB 灯

| 功能 | GPIO | 数量 | 状态 |
|------|------|------|------|
| DATA | 48 | 8 | ✅ 已验证：逐颗点亮实测 8 颗，颜色顺序 GRB |

驱动用 FastLED：`FastLED.addLeds<WS2812B, 48, GRB>(leds, 8)`，封装见 `boards/lcd_085/led.cpp`。

---

## 电源与电池管理

| 项目 | 参数 |
|------|------|
| USB 供电 | 5V via Type-C |
| 电池接口 | MX1.25 2PIN，3.7V 锂电池 |
| 充放电管理 | 板载充放电芯片 |

> ⚠️ **电源锁存**：板子使用软件锁存电路。从电池供电时，必须在代码 `setup()` 最开始将 **GPIO2 拉高**，否则松开 PWR 键后会自动断电。

| 功能 | GPIO | 方向 | 说明 |
|------|------|------|------|
| 电源锁存 | **2** | OUTPUT HIGH | 拉高=保持供电；拉低=关机 |
| 充电状态 | **3** | INPUT PULLUP | 低电平=正在充电 |
| 电池电压ADC | **1** | ADC输入 | 读取电池电压（需×3倍补偿）|

---

## LovyanGFX 完整配置模板

```cpp
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

class LGFX : public lgfx::LGFX_Device {
    lgfx::Panel_GC9107 _panel_instance;
    lgfx::Bus_SPI      _bus_instance;
public:
    LGFX() {
        { // SPI 总线
            auto cfg = _bus_instance.config();
            cfg.spi_host   = SPI2_HOST;
            cfg.spi_mode   = 0;          // CPOL=0, CPHA=0
            cfg.freq_write = 40000000;   // 40 MHz
            cfg.pin_sclk   = 38;
            cfg.pin_mosi   = 39;
            cfg.pin_miso   = -1;         // 不需要
            cfg.pin_dc     = 45;
            _bus_instance.config(cfg);
            _panel_instance.setBus(&_bus_instance);
        }
        { // 面板参数
            auto cfg = _panel_instance.config();
            cfg.pin_cs        = 21;
            cfg.pin_rst       = 40;
            cfg.memory_width  = 132;     // GC9107 GRAM 实际列数
            cfg.memory_height = 160;     // GC9107 GRAM 实际行数
            cfg.panel_width   = 128;     // 物理显示列数
            cfg.panel_height  = 128;     // 物理显示行数
            cfg.offset_x      = 0;       // ✅ 实测值（不是官方文档的 2）
            cfg.offset_y      = 32;      // ✅ 实测值（不是官方文档的 1），160-128=32
            cfg.invert        = false;   // ✅ 初始化表已是正常极性，置 true 会整体反色
            cfg.rgb_order     = false;   // false = BGR（GC9107 原生）
            _panel_instance.config(cfg);
        }
        setPanel(&_panel_instance);
    }
};

// 背光控制（在 setup() 中）
// pinMode(46, OUTPUT);
// digitalWrite(46, HIGH);  // 高电平开背光
```

---

## PlatformIO 配置（platformio.ini）

完整配置见项目根目录的 [`platformio.ini`](../../platformio.ini)。三个**必须手动补**的点：

```ini
; board = esp32-s3-devkitc-1 默认按 N8（无 PSRAM / 4MB 分区）配置，
; 而本板模组是 ESP32-S3-PICO-1-N8R8（8MB Flash + 8MB OPI PSRAM）
board_build.arduino.memory_type = qio_opi   ; ← 不加这句，8MB PSRAM 完全用不了
board_upload.flash_size = 8MB
board_build.partitions = default_8MB.csv    ; ← 不加则 app 分区只有 1.3MB

build_flags =
    -DBOARD_HAS_PSRAM
    -DARDUINO_USB_MODE=1
    -DARDUINO_USB_CDC_ON_BOOT=1             ; ← 本板无独立 UART 桥，日志必须走 USB CDC
```

> ⚠️ 这三项漏配不会报错，只会在后期以"malloc 失败""固件装不下""串口没输出"
> 的形式爆出来，比花屏难查得多。自检程序会检查前两项。

**实测值**：PSRAM 8386231 字节（注意不是整 8388608，有少量保留，
判断是否启用请用 `> 7MB` 而不是 `>= 8MB`）；Flash 8388608 字节；app 分区 3342336 字节。

---

## 进入 Bootloader 模式（无 RST 键）

1. 按住 **BOOT** 键
2. 拔出 USB 线（断电）
3. 重新插入 USB 线（上电）
4. 松开 **BOOT** 键

---

## 外设验证总表

最近一次 `bsp_selftest()` 实测结果（**2026-08-06，v0.11.0，重构后固件**）：
**11 PASS / 0 WARN / 0 FAIL** —— 完整日志见
[baseline/selftest_lcd_085.log](../../../baseline/selftest_lcd_085.log)。

这是**重构后的固件第一次在实物上跑**。此前表内所有结论来自 2026-08-04 重构前那版固件；
重构改过引脚宏名、按键 API 与显示抽象，所以本轮不是走过场。

| 外设 | 状态 | 实测结论（2026-08-06） |
|------|------|----------|
| LCD GC9107 | ✅ 已验证 | 标定图四边最外侧全红、无雪花；驱动实际宽高 128x128 off0,32 |
| PSRAM | ✅ 已验证 | 8386183 字节（8MB OPI）|
| Flash | ✅ 已验证 | 8388608 字节，app 分区 3.3MB |
| I2C 总线 | ✅ 已验证 | SDA=42 / SCL=41，扫到 0x18、0x40 |
| ES8311（放音编解码）| ✅ 已验证 | 0x18 在线，放音出声 |
| ES7210（麦克风编解码）| ✅ 已验证 | 0x40 在线，MIC1+MIC2 |
| WiFi | ✅ 已验证 | 扫到 2 个 AP，最强 -41 dBm，天线正常 |
| 按键 ×3 | ✅ 已验证 | BOOT(0)/KEY(4)/PWR(5)；本轮 KEY 与 PWR 各由一次**单键**动作确认 |
| 背光 GPIO46 | ✅ 已验证 | LEDC PWM 可调亮度 |
| SD 卡 | ✅ 已验证 | SD_MMC 4-bit 挂载成功，SDHC 29818 MB |
| 电池 ADC | ✅ 已验证 | 接 1000mAh 电池实测 4123 mV / 100% |
| 电源锁存 GPIO2 | ⚠️ 部分验证 | 拉高动作正常（板子跑得起来）；**电池供电下长按 PWR 真正断电从未实测**，本轮长按只在插着 USB 时做过，屏上打的正是 "USB powered: latch off has no effect" |
| 充电检测 GPIO3 | ⚠️ 待复测 | 本轮三次读数均为 `raw1`（满电停充），与「引脚根本没工作」表现完全一致，见下方说明 |
| WS2812B RGB 灯 | ✅ 已验证 | GPIO48，实测 8 颗逐颗点亮，颜色顺序 GRB 正确 |
| ES7210 录音 | ✅ 已验证 | MIC1+MIC2，电平表对说话明显冲高、停下回落 |
| I2S 放音 | ✅ 已验证 | 开机三声上行音阶正常出声，`bsp_audio_tone()` 可用 |
| NS4150 功放 PA_CTRL(7) | ✅ 已验证 | 高电平使能，随放音开关可抑制爆音 |
| 蓝牙 BLE | ❌ 未测 | 与 WiFi 共用射频，WiFi 通过则大概率正常 |

> **PSRAM 字节数与 08-04 那次差 48 字节**（8386231 → 8386183）。这是可用堆随固件
> 布局浮动，不是硬件变化；`platformio.ini` 的 PSRAM 配置本轮未动。判 PASS 用的是
> 7MB 阈值，两个值都远在其上。

### 本表的两处诚实边界

- **没有照片存档。** 标定图与跑灯均为硬件持有者当场目视判读，仓库里没有留照片。
  VERSIONING §4 verified 准入条件④要求「完整自检日志与照片存档」，日志已有、照片没有。
- **「11 PASS」不等于「与重构前一致」。** 重构前的 `selftest_before.log` 从来不存在，
  `baseline/selftest_lcd_085.log` 是本轮**新建**的对照物。EVALUATION B3 的逐行 diff
  本轮**没有真正执行**，下一轮才谈得上。

### 剩余待办

1. **电源锁存 GPIO2 的实战验证** —— 拔掉 USB 后靠电池继续运行，以及长按 PWR 2 秒
   能否真正断电。**这是本板升 `verified`/`v1.0.0` 的唯一硬卡点**（VERSIONING §4 准入①：
   每个置 1 的能力宏都要有实机记录，而 `BSP_HAS_PWR_LATCH=1`）。运行画面已支持观察。
2. **充电检测 GPIO3** —— 需放电到 4.0V 以下再插 USB 复测（原因见上）。
3. **BLE** —— 与 WiFi 共用射频，未单独验证。
4. **四麦 TDM** —— 当前录音只用 MIC1+MIC2（标准 I2S）。
   ES7210 在 3 路及以上会切 TDM 模式，需要另配 I2S TDM 时隙。
5. **`BSP_BAT_ADC_RATIO=3.0f` 的本板标定** —— 本轮读到 4123 mV 落在合理区间，
   但**这证不到分压比**（SOURCES §4.2）。需万用表读端电压回算。

---

## LCD 标定记录

经实机烧录测试确认（2026-08-04）：

| 配置 | 状态 |
|------|------|
| LCD SPI 引脚（38/39/45/40/21）| ✅ 已验证 |
| 背光 GPIO46 HIGH | ✅ 已验证 |
| 按键 GPIO0/4/5 | ✅ 已验证 |
| 电源锁存 GPIO2 HIGH | ✅ 已验证 |
| `memory 132×160 / panel 128×128` | ✅ 已验证 |
| **`offset_x = 0, offset_y = 32`** | ✅ **已验证（四边像素标尺完全对齐、无雪花）** |
| **`invert = false`** | ✅ **已验证（红绿蓝黄显示正确）** |
| `rgb_order = false`（BGR）| ✅ 已验证 |
| ~~`offset_x=2, offset_y=1`（官方文档值）~~ | ❌ 错误，见下 |
| ~~`offset_rotation = 2`~~ | ❌ 不需要，反而引入 180° 旋转 |

### 标定过程（实机照片证据，2026-08-04）

分四步逼近，每步的现象与结论：

| # | 配置 | 屏幕现象 | 结论 |
|---|------|----------|------|
| 1 | `invert=true, off=(2,1)`，手写 MADCTL 0xC8 | 四色条显示成 洋红/黄/蓝/雪花 | 洋红=绿的反色、黄=蓝的反色 → **颜色反相了一次**；条带上移 ~32 行、底部 32 行雪花 → **纵向 offset 错**。手写的 0xC8 被 `setRotation()` 覆盖，未生效 |
| 2 | `invert=false, off=(2,1), offset_rotation=2` | 颜色正确；画面 180° 旋转；仍上移 ~30 行、底部雪花 | 翻转后 `rowstart=160-(128+1)=31`，但正确值是 0 → 反推 **`offset_y = 32`** |
| 3 | `invert=false, off=(2,32)` | 雪花消失、上下边框到位；左边 2 列彩色噪点、右边标尺最外侧是蓝色 | 右边被切掉 2 像素 → **`offset_x = 0`** |
| 4 | `invert=false, off=(0,32)` | 四边像素标尺最外侧均为红色，无雪花 | ✅ **完全对齐** |

标定用的"像素标尺"技巧：每条边最外面 4 个像素画成固定的 红→绿→蓝→黄 序列，
看最外侧露出哪个颜色就知道被切掉了几像素（红=0、绿=1、蓝=2、黄=3），
一次烧录即可读出四个方向的精确偏差。代码见 `src/main.cpp` 的标定版本。
