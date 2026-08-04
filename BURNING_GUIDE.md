# ESP32-S3-LCD-0.85 项目烧录指南

本文档详细介绍了如何针对微雪 (Waveshare) **ESP32-S3-LCD-0.85** 开发板进行固件编译与烧录，包括正常烧录流程、手动进入 Bootloader 模式（无 Reset 键场景）以及常见问题排查。

---

## 🛠️ 开发环境要求

- **IDE/插件**: VSCode + PlatformIO 扩展
- **CLI 工具** (可选): PlatformIO Core CLI (`pio`)
- **驱动**: 确保 Windows 已安装 ESP32-S3 USB 串口驱动（大部分 Windows 10/11 可自动识别为 `COMx` 端口）

---

## 🚀 正常烧录流程

### 方式 1：使用 PlatformIO IDE 界面 (推荐)

1. 将 ESP32-S3-LCD-0.85 通过 Type-C 数据线连接至电脑。
2. 打开 VSCode 中的 PlatformIO 侧边栏 (小蚂蚁图标 🐜)。
3. 在 **Project Tasks** 下展开 `esp32-s3-devkitc-1` 节点。
4. 点击 **Build** 进行编译。
5. 点击 **Upload** 进行自动烧录。
6. 点击 **Monitor** 查看串口日志输出。

### 方式 2：使用命令行 (CLI)

在项目根目录下打开终端执行：

```bash
# 仅编译
pio run

# 编译并自动烧录（PlatformIO 会自动检测 COM 口）
pio run --target upload

# 烧录并打开串口监视器 (波特率 115200)
pio run --target upload --target monitor
```

---

## ⚡ 手动进入下载模式 (Bootloader 模式)

当遇到以下情况时，ESP32-S3 可能会无法自动复位下载（表现为 `Connecting...` 超时）：
- 固件死循环或崩溃导致串口被占用
- 启用了某些休眠模式
- 电源锁存未正确配置

由于该开发板**没有独立的 RESET/RST 复位按键**，请按照以下步骤手动进入 Bootloader 下载模式：

1. **按住 BOOT 键** 不松开。
2. **拔掉 USB 线**（断电）。
3. **重新插上 USB 线**（通电）。
4. **松开 BOOT 键**。
5. 此时芯片已锁定在硬件 Bootloader 模式下，再次运行烧录命令（`pio run --target upload`）即可 100% 成功烧录。
6. 烧录完成后重新插拔一次 USB 或通过软件命令复位即可恢复正常运行。

---

## ⚠️ 烧录与电源关键注意事项

### 1. 电池供电锁存 (关键!)
如果拔掉 USB 线使用电池供电，**必须**在代码 `setup()` 函数的第一行将 **GPIO 2** 拉高，否则按下 PWR 键启动后松手就会断电：

```cpp
void setup() {
    // 必须最先拉高 GPIO 2 进行电源锁存
    pinMode(2, OUTPUT);
    digitalWrite(2, HIGH);
    
    // 其他初始化...
}
```

### 2. 串口打印调试
在 PlatformIO 中，若需在烧录后看 `Serial.print()` 输出，请确保 `platformio.ini` 中包含：
```ini
monitor_speed = 115200
```
并在 `setup()` 中初始化：
```cpp
Serial.begin(115200);
```

---

## 📁 项目相关文档链接

- [硬件引脚与驱动详细配置 (docs/hardware_config.md)](docs/hardware_config.md)
- [踩坑与显示/噪点/MADCTL修复排查记录 (test/README.md)](test/README.md)
