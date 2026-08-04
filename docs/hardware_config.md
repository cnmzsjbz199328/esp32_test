# Waveshare ESP32-S3-LCD-0.85 硬件配置参考

> 官方文档：https://docs.waveshare.net/ESP32-S3-LCD-0.85  
> 官方 Demo：https://files.waveshare.net/wiki/ESP32-S3-LCD-0.85/ESP32-S3-LCD-0.85-Demo.zip  
github仓库：https://github.com/waveshareteam/ESP32-S3-LCD-0.85
> SKU：33878（中文版）/ 33877（英文版）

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
| KEY（PLUS）| **5** | 低电平（INPUT_PULLUP）| 自定义功能 |
| PWR | **4** | 低电平（INPUT_PULLUP）| 电源控制 / 自定义功能 |

---

## 音频

| 芯片 | 功能 |
|------|------|
| ES8311 | 音频编解码（I2C 控制 + I2S 数据）|
| NS4150 | 音频功率放大器 |
| ES7210 | 四麦克风阵列编解码 |

---

## 存储

| 外设 | 接口 | 备注 |
|------|------|------|
| Micro SD 卡槽 | SPI | 支持读写，可用于音频/数据 |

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

```ini
[env:esp32-s3-devkitc-1]
platform = espressif32
board = esp32-s3-devkitc-1
framework = arduino
lib_deps =
    lovyan03/LovyanGFX @ ^1.2.0
monitor_speed = 115200
```

> ⚠️ **Serial 注意**：使用 `Serial.println()` 需在 Arduino IDE 的 Tools 菜单中启用
> **"USB CDC On Boot"** 选项，或在代码中声明 HWCDC 对象。

---

## 进入 Bootloader 模式（无 RST 键）

1. 按住 **BOOT** 键
2. 拔出 USB 线（断电）
3. 重新插入 USB 线（上电）
4. 松开 **BOOT** 键

---

## 板上已验证的引脚配置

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
