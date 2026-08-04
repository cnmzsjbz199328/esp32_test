# Waveshare ESP32-S3-LCD-0.85 踩坑排查记录

> 适用固件框架：PlatformIO + Arduino + LovyanGFX  
> 硬件：Waveshare ESP32-S3-LCD-0.85（SKU 33878）  
> 日期：2026-08-04

---

## 问题一：IntelliSense 报错 `cannot open source file "Arduino.h"`

**现象**：VSCode 中所有 `#include` 都显示红色波浪线，但编译烧录正常。

**原因**：VSCode 的 C/C++ IntelliSense 扩展找不到 ESP32 Arduino SDK 头文件路径。

**解决**：在项目根目录创建 `.vscode/c_cpp_properties.json`，将 ESP32 SDK 路径加入 `includePath`。

---

## 问题二：屏幕完全不亮

**现象**：烧录成功，但屏幕没有任何显示，背光也不亮。

**原因排查过程**：
1. 初始引脚配置（SCLK:6, MOSI:7, DC:14, RST:13, CS:15, BL:21）完全错误，来源不可靠。
2. LovyanGFX 的 `Light_PWM` 背光控制在此板上初始化失败，导致背光始终不亮。

**正确引脚**（来源：官方 Demo `bsp_display.h` + `04_gfx_helloworld.ino`）：

| 功能 | GPIO |
|------|------|
| SCLK | 38 |
| MOSI | 39 |
| DC   | 45 |
| RST  | 40 |
| CS   | 21 |
| BL   | **46**（直接 `digitalWrite(46, HIGH)` 开背光，不要用 Light_PWM）|

**解决**：
```cpp
// 背光不要用 LovyanGFX 的 Light_PWM，直接 GPIO 控制
pinMode(46, OUTPUT);
digitalWrite(46, HIGH);
```

---

## 问题三：屏幕下方 1/4 出现随机噪点

**现象**：屏幕上方 3/4 显示正常，下方 32 行显示随机花点。

**原因**：GC9107 控制器内部 GRAM 是 **132 列 × 160 行**，但物理面板只有 128×128。
LovyanGFX 在不指定 `memory_width/height` 的情况下，默认 GRAM 与面板等大，导致写入窗口地址对不齐，下方 GRAM 未初始化区域被显示出来。

**解决**：
```cpp
cfg.memory_width  = 132;  // GC9107 控制器实际 GRAM 列数
cfg.memory_height = 160;  // GC9107 控制器实际 GRAM 行数
cfg.panel_width   = 128;  // 物理显示列数
cfg.panel_height  = 128;  // 物理显示行数
cfg.offset_x      = 2;
cfg.offset_y      = 1;
```

> ⚠️ 注意：`memory_height` 正确值是 **160**，不是 132。官方文档描述"128×160 控制器"即指此。

---

## 问题四：颜色显示错误（红→紫，绿→黄，蓝正确）

**现象**：
- 红色区域显示为紫红/洋红
- 绿色区域显示为黄色
- 蓝色区域显示正确
- 黄色区域显示噪点

**诊断方法**：画 4 个颜色分块（每块 32 行），观察哪个块颜色错误。蓝色正确说明行地址本身没问题，但颜色通道错误。

**根本原因**：LovyanGFX 的 `Panel_GC9107` 默认发送的 MADCTL 寄存器值（0x36）与官方驱动不同。

官方 `Arduino_GC9107.cpp` 的 rotation=0 设置：
```cpp
r = GC9107_MADCTL_MY | GC9107_MADCTL_MX | GC9107_MADCTL_BGR;
// = 0x80 | 0x40 | 0x08 = 0xC8
```

| 位 | 值 | 效果 |
|----|-----|------|
| MY (0x80) | 行从下到上扫描 | 影响行方向 |
| MX (0x40) | 列从右到左扫描 | 影响列方向 |
| BGR (0x08) | B/R 颜色通道互换 | **不设置则红显紫** |

LovyanGFX 默认缺少这三个标志，导致颜色和扫描方向均错误。

**解决**：在 `lcd.init()` 之后手动覆写 MADCTL 寄存器：
```cpp
lcd.init();

// 强制写入与官方 Arduino_GC9107 驱动一致的 MADCTL
lcd.startWrite();
lcd.writeCommand(0x36); // MADCTL
lcd.writeData(0xC8);    // MY | MX | BGR
lcd.endWrite();

lcd.setRotation(0);
```

同时在 LovyanGFX 配置中加入：
```cpp
cfg.invert    = true;   // IPS 面板需要反色（对应 INVON 命令）
cfg.rgb_order = false;  // BGR 颜色顺序（GC9107 原生顺序）
```

---

## 问题五：断开 USB 后屏幕熄灭（电池供电无法保持）

**现象**：连接 USB 时正常工作；拔掉 USB 后，必须一直按住 PWR 键屏幕才亮，松手即灭。

**原因**：板子使用**软件电源锁存电路**。PWR 按键（GPIO4）只是触发信号，需要固件主动将 **GPIO2 拉高** 来锁存电源开关，否则松开 PWR 后电路自动断电。

**解决**：在 `setup()` 最开始（第一行）拉高 GPIO2：
```cpp
void setup() {
    // 必须最先执行，否则从电池启动时会立即断电
    pinMode(2, OUTPUT);
    digitalWrite(2, HIGH);  // 锁存电源

    // ... 其余初始化
}
```

**相关引脚**（来源：官方 `bsp_power_manager.c`）：

| 功能 | GPIO | 方向 |
|------|------|------|
| 电源锁存 | 2 | OUTPUT HIGH = 保持供电 |
| 充电状态检测 | 3 | INPUT PULLUP，低电平=充电中 |
| 电池电压 ADC | 1 | ADC 输入，需×3 补偿 |

---

## 完整可用的 LovyanGFX 配置模板

```cpp
#include <Arduino.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

class LGFX : public lgfx::LGFX_Device {
    lgfx::Panel_GC9107 _panel_instance;
    lgfx::Bus_SPI      _bus_instance;
public:
    LGFX() {
        {
            auto cfg = _bus_instance.config();
            cfg.spi_host   = SPI2_HOST;
            cfg.spi_mode   = 0;
            cfg.freq_write = 40000000;
            cfg.pin_sclk   = 38;
            cfg.pin_mosi   = 39;
            cfg.pin_miso   = -1;
            cfg.pin_dc     = 45;
            _bus_instance.config(cfg);
            _panel_instance.setBus(&_bus_instance);
        }
        {
            auto cfg = _panel_instance.config();
            cfg.pin_cs        = 21;
            cfg.pin_rst       = 40;
            cfg.memory_width  = 132;   // GC9107 实际 GRAM 列
            cfg.memory_height = 160;   // GC9107 实际 GRAM 行
            cfg.panel_width   = 128;
            cfg.panel_height  = 128;
            cfg.offset_x      = 2;
            cfg.offset_y      = 1;
            cfg.invert        = true;  // IPS 反色
            cfg.rgb_order     = false; // BGR 顺序
            _panel_instance.config(cfg);
        }
        setPanel(&_panel_instance);
    }
};

LGFX lcd;

void setup() {
    // 1. 电源锁存（最先！）
    pinMode(2, OUTPUT);
    digitalWrite(2, HIGH);

    // 2. 背光（直接 GPIO，不用 Light_PWM）
    pinMode(46, OUTPUT);
    digitalWrite(46, HIGH);

    // 3. 初始化显示
    lcd.init();

    // 4. 修正 MADCTL（关键！覆盖 LovyanGFX 的默认值）
    lcd.startWrite();
    lcd.writeCommand(0x36); // MADCTL
    lcd.writeData(0xC8);    // MY | MX | BGR = 官方 rotation=0 配置
    lcd.endWrite();

    lcd.setRotation(0);
    lcd.fillScreen(TFT_BLACK);
}
```

---

## 进入 Bootloader 模式（此板无 RST 键）

1. 按住 **BOOT** 键
2. 拔出 USB 线（断电）
3. 重新插入 USB 线（上电）
4. 松开 **BOOT** 键

---

## 参考资源

- 官方文档：https://docs.waveshare.net/ESP32-S3-LCD-0.85
- 官方 Demo 下载：https://files.waveshare.net/wiki/ESP32-S3-LCD-0.85/ESP32-S3-LCD-0.85-Demo.zip
- 关键文件：`Arduino/libraries/GFX_Library_for_Arduino/src/display/Arduino_GC9107.h`（含 MADCTL 值）
- 关键文件：`ESP-IDF/01_factory/components/esp_bsp/bsp_power_manager.c`（含电源 GPIO）
- 关键文件：`ESP-IDF/01_factory/components/esp_bsp/bsp_display.h`（含 SPI 引脚）
