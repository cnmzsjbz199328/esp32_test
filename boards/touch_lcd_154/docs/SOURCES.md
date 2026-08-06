# ESP32-S3-Touch-LCD-1.54 资料来源档案

> 本档案只记录**实际拿到并读过**的资料。未获取的一律进第 2 节，不得出现在第 1、3、4 节。
> 第 3 节的「来源」必须与 `bsp_pins.h` 行内标记文字一致 —— `tools/check_status_sync.py` 会交叉比对。

## 1. 已获取的资料

| # | 类型 | 名称/URL | 获取日期 | 本地路径 | 是否读完 |
|---|---|---|---|---|---|
| 1 | Wiki 主页 | https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.54 | 2026-08-06 | — | 是（正文与结构图） |
| 2 | 官方示例 | github.com/waveshareteam/ESP32-S3-Touch-LCD-1.54 → examples/ESP32-S3-LCD-1.54-demo/Arduino-3.2.0/examples/04_gfx_helloworld | 2026-08-06 | — | 是 |
| 3 | 官方示例 | 同上仓库 → examples/.../09_lvgl_arduino_v9 | 2026-08-06 | — | 是（只读 #define 与总线构造） |
| 4 | 官方示例 | 同上仓库 → examples/.../02_button_example | 2026-08-06 | — | 是（只读 #define） |
| 5 | Wiki 引脚表 | 同 #1 的「Pinout Definition」完整引脚表 + 板载资源清单 + LCD and Its Controller | 2026-08-06 | — | 是（**全表 48 行逐行读完**） |
| 6 | 原理图 PDF | ESP32-S3-Touch-LCD-1.54.pdf (ESP32-S3-LCD-1.54-Schematic.pdf), https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-1.54/ESP32-S3-LCD-1.54-Schematic.pdf | 2026-08-06 | boards/touch_lcd_154/docs/refs/ESP32-S3-LCD-1.54-Schematic.pdf | 是（单页原理图，电源分压电路、MOSFET背光电路与 46 个 GPIO 逐网络与 coordinates 读完） |
| 7 | Wiki 子页 | AI 应用教程 (wiki-02-ai-application-tutorial.pdf) | 2026-08-06 | — | 是 |
| 8 | Wiki 子页 | 固件烧录与擦除 (wiki-03-firmware-flashing-and-erasing.pdf) | 2026-08-06 | — | 是 |
| 9 | Wiki 子页 | Resources & Documents (wiki-04-resources.pdf) | 2026-08-06 | — | 是（提取直链成功获取原理图） |
| 10 | Wiki 子页 | User Guide (wiki-05-user-guide.pdf) | 2026-08-06 | — | 是（17 页全读） |
| 11 | Wiki 子页 | Development Environment Setup - Arduino (wiki-06-working-with-arduino.pdf) | 2026-08-06 | — | 是（27 页全读） |
| 12 | Wiki 子页 | Development Environment Setup - ESP-IDF (wiki-07-working-with-esp-idf.pdf) | 2026-08-06 | — | 是（18 页全读） |
| 13 | Wiki 子页 | XiaoZhi AI Application Tutorial (wiki-08-xiaozhi-ai-application-tutorial.pdf) | 2026-08-06 | — | 是（17 页全读） |
| 14 | Datasheet | ES8311 Datasheet，https://files.waveshare.com/wiki/common/ES8311.DS.pdf | 2026-08-06 | archive/touch_lcd_154/ES8311.DS.pdf | 是（31 页；REGISTER 0XFD/0XFE 给出 chip-id **期望值**） |
| 15 | Datasheet | ES7210 Datasheet，https://files.waveshare.com/wiki/common/ES7210-datasheet.pdf | 2026-08-06 | archive/touch_lcd_154/ES7210-datasheet.pdf | 是（11 页；是产品简介不是寄存器手册，见 §2） |
| 16 | Datasheet | CST816S Datasheet EN，https://files.waveshare.com/wiki/common/CST816S_Datasheet_EN.pdf | 2026-08-06 | archive/touch_lcd_154/CST816S_Datasheet_EN.pdf | 是（10 页；印出 7-bit 从机地址 0x15） |
| 17 | Datasheet | CST816S 寄存器声明书，https://files.waveshare.com/wiki/common/CST816S_register_declaration.pdf | 2026-08-06 | archive/touch_lcd_154/CST816S_register_declaration.pdf | 是（5 页，完整寄存器表） |

> 八份 wiki PDF 原件**未入库**，存放在不被跟踪的 `archive/touch_lcd_154/`，
> 清单是被跟踪的 [refs/archive.json](refs/archive.json)（含字节数、sha256、来源 URL）。
> 校验跑 `python tools/harvest_pdf.py --verify touch_lcd_154`。

## 2. 未能获取的资料

| 类型 | 找过哪些地方 | 影响 |
|---|---|---|
| CST816S **ChipID 的期望值** | 手册与寄存器声明书均已取（§1 #16/#17） | 寄存器映射已解决；`ChipID@0xA7` / `ProjID@0xA8` / `FwVersion@0xA9` 三个身份寄存器都有了，**但手册没有印出 ChipID 应当读到什么** —— 与 ES8311 不同，这里仍只能读不能判 |
| ES7210 **寄存器手册** | 手册已取（§1 #15） | 拿到的 11 页是**产品简介，不是寄存器手册** —— 没有寄存器表，没有 chip-id 寄存器，也没印出从机地址（只说 AD0/AD1 两脚决定 I2C 地址）。ES7210 的身份至今仍靠 wiki 载明 + 地址吻合 |
| 芯片 chip-id 的**判定依据** | 见上两行 | **ES8311 已解决**（0xFD=0x83 / 0xFE=0x11，手册印出，v0.11.0 起自检真判）。CST816S 的地址有了手册背书但 ChipID 期望值仍无。**ES7210 一样都没有** —— 四颗器件里只有一颗做到了「认出来」 |

> **本节变化**：原理图 PDF 现已获取（见 §1 #6），因此电池分压与背光电路已具备原理图级来源。

## 3. 关键参数来源对照

值全部来自官方示例（§1 的 2/3/4），v0.3.0 起其中多数已由实机自检坐实，
「来源」列因此记为实机 —— 值未变，只是可信度提升（VERSIONING.md §3.1 MINOR ③）。
原理图 PDF 获取后（§1 #6），新增原理图级 [REF] 印证。

| 参数 | 值 | 来源 | 位置 |
|---|---|---|---|
| BSP_PIN_LCD_SCLK | 38 | 实机 | 标定图正常，显示链路整体验证 |
| BSP_PIN_LCD_MOSI | 39 | 实机 | 标定图正常，显示链路整体验证 |
| BSP_PIN_LCD_MISO | -1 | 实机 | 只写不接，实机无需读回 |
| BSP_PIN_LCD_DC | 45 | 实机 | 标定图正常，显示链路整体验证 |
| BSP_PIN_LCD_RST | 40 | 实机 | 标定图正常，显示链路整体验证 |
| BSP_PIN_LCD_CS | 21 | 实机 | 标定图正常，显示链路整体验证 |
| BSP_PIN_LCD_BL | 46 | 实机 | 高电平点亮，实机屏幕亮起 |
| BSP_LCD_SPI_HOST | SPI2_HOST | 实机 | 随显示链路整体验证 |
| BSP_LCD_SPI_FREQ | 40000000 | 实机 | 该频率下实机无花屏，未上探极限 |
| BSP_LCD_W | 240 | 实机 | 自检 LCD 项报 240x240 |
| BSP_LCD_H | 240 | 实机 | 自检 LCD 项报 240x240 |
| BSP_LCD_MEM_W | 240 | Wiki | wiki 称 GRAM 240x320，rotation 0 下未被检验 |
| BSP_LCD_MEM_H | 320 | Wiki | wiki 称 GRAM 240x320，rotation 0 下未被检验 |
| BSP_LCD_OFFSET_X | 0 | 实机 | 标定图四色边框贴满四边，无平移 |
| BSP_LCD_OFFSET_Y | 0 | 实机 | 标定图四色边框贴满四边，无平移 |
| BSP_LCD_INVERT | true | 实机 | 标定图未反色，改 false 会整体反色 |
| BSP_LCD_RGB_ORDER | false | 实机 | 标定图红绿蓝顺序正确，false = BGR |
| BSP_PIN_I2C_SDA | 42 | 实机 | 扫描到 4 个设备，引脚确认 |
| BSP_PIN_I2C_SCL | 41 | 实机 | 扫描到 4 个设备，引脚确认 |
| BSP_I2C_FREQ | 400000 | 实机 | 该频率下扫描正常 |
| BSP_ES8311_ADDR | 0x18 | 实机+wiki | 三遍稳定在线，wiki 载明为 ES8311 |
| BSP_ES8311_CHIP_ID1 | 0x83 | 实机+Datasheet | 实机读 REGISTER 0XFD = 0x83，与 ES8311 Datasheet (DEFAULT 1000 0011) 一致 |
| BSP_ES8311_CHIP_ID2 | 0x11 | 实机+Datasheet | 实机读 REGISTER 0XFE = 0x11，与 ES8311 Datasheet (DEFAULT 0001 0001) 一致 |
| BSP_ES7210_ADDR | 0x40 | 实机+wiki | 三遍稳定在线，wiki 载明为 ES7210 |
| BSP_QMI8658_ADDR | 0x6B | 实机+wiki | 三遍稳定在线，wiki 载明为 QMI8658 |
| BSP_QMI8658_ACC_LSB_PER_G | 4096 | 实机 | 实机：静止三轴模长 4042/3987 LSB 两姿态均为 1g |
| BSP_PIN_BAT_ADC | 1 | 实机 | 接锂电池后 10 次开机稳定读出 raw≈1370mV，悬空脚不会给出这个值 |
| BSP_BAT_ADC_RATIO | 3.0f | 原理图 | 原理图上臂 R27(200K) + 下臂 R32(100K)，(200K+100K)/100K = 3.0 |
| BSP_PIN_BAT_EN | 2 | 实机 | 拔掉 USB 后板子继续运行，电源锁存成立 |
| BSP_PIN_CHARGE_STAT | 3 | Wiki | 官方表 IO3 CHG_STAT |
| BSP_PIN_IMU_INT | 6 | Wiki | 官方表 IO6 IMU_INT |
| BSP_PIN_PA_CTRL | 7 | 实机 | 听见 1kHz，功放使能成立 |
| BSP_PIN_I2S_MCLK | 8 | 实机 | 听见 1kHz，放音链路整体验证 |
| BSP_PIN_I2S_BCLK | 9 | 实机 | 听见 1kHz，放音链路整体验证 |
| BSP_PIN_I2S_LRCK | 10 | 实机 | 听见 1kHz，放音链路整体验证 |
| BSP_PIN_I2S_DIN | 11 | 实机 | 对麦说话时屏幕底部电平条随之起伏 |
| BSP_PIN_I2S_DOUT | 12 | 实机 | 听见 1kHz，放音链路整体验证 |
| BSP_PIN_SD_D2 | 13 | 实机 | 6 次冷启动 SD_MMC 4-bit 挂载 + rw 校验通过 |
| BSP_PIN_SD_D3 | 14 | 实机 | 6 次冷启动 SD_MMC 4-bit 挂载 + rw 校验通过 |
| BSP_PIN_SD_CMD | 15 | 实机 | 6 次冷启动 SD_MMC 4-bit 挂载 + rw 校验通过 |
| BSP_PIN_SD_CLK | 16 | 实机 | 6 次冷启动 SD_MMC 4-bit 挂载 + rw 校验通过 |
| BSP_PIN_SD_D0 | 17 | 实机 | 6 次冷启动 SD_MMC 4-bit 挂载 + rw 校验通过 |
| BSP_PIN_SD_D1 | 18 | 实机 | 6 次冷启动 SD_MMC 4-bit 挂载 + rw 校验通过 |
| BSP_PIN_TP_INT | 48 | Wiki | 官方表 IO48 TP_INT，中断未被使用或验证 |
| BSP_PIN_TP_RST | 47 | 实机 | 拉高后 0x15 才应答，复位脚身份确认 |
| BSP_CST816_ADDR | 0x15 | 实机+Datasheet | 释放复位后三遍稳定应答 + CST816S Datasheet: 7-bit device address 0x15 |
| BSP_PIN_BTN_BOOT | 0 | 实机+wiki | 实测：物理 BOOT 键 = GPIO0，官方名 KEY_MINUS |
| BSP_PIN_BTN_KEY | 4 | 实机+wiki | 实测：物理 KEY 键 = GPIO4，官方名 KEY_PLUS |
| BSP_PIN_BTN_PWR | 5 | 实机+wiki | 实测：物理 PWR 键 = GPIO5，官方名 KEY_PWR |

**已知缺口**（v0.15.0 IMU 实机验证后重排）：

- **姿态链路已实测通过，但器件身份仍未证。** 两件事必须分开记：
  - ✅ 0x6B 上是一颗**工作正常的三轴加速度计**，换算比例 4096 LSB/g。
    判据是重力 —— 静止模长两姿态分别为 0.99g / 0.97g（自检 v0.15.0 报 994mg）。
    **这条不依赖任何手册**，也不可能靠巧合成立（见 §4.11）。
  - ❌ 它**是不是 QMI8658**，仍然只有「地址在线 + wiki 载明」。
    0x00/0x01 读到 05 7C，但 QMI8658 datasheet 未入档（§2），没有期望值可对。
    自检因此只打印这两个字节，不判定 —— 与 v0.11.0 之前的 ES8311 同一处境。

- **音频与 SD 的十二根线全部实测通过**（IO7~IO18）。放音五根由「听见 1kHz」坐实，
  录音的 `I2S_DIN`(IO11) 由「电平条随说话起伏」单独坐实 —— 那五根一点都证不到它，
  两组线不同，判据也必须不同。SD 六根由 6 次冷启动 `rwOK` 坐实。
- **`BSP_PIN_BAT_EN`(IO2) 锁存已证实**：拔掉 USB 后板子继续运行。
- **ES8311 身份已证实** —— 实机读 0xFD/0xFE = 0x83/0x11，与手册期望值一致。
  剩下三颗（ES7210 @0x40、QMI8658 @0x6B、CST816 @0x15）仍只有「地址在线 + wiki 载明」，
  一个 chip-id 都没读。ES7210 拿到的 11 页是产品简介、CST816S 手册没印 ChipID 期望值，
  所以这三颗**不是没做，是没有期望值可判**（§4.9）。
- **电池分压比仍是 `[REF]`**：电池为 3.7V 标称 1000mAh 锂电（3.0~4.2V），
  实测 raw≈1372mV ⇒ **ratio ∈ [2.19, 3.07]**，1.5 由此被第二次排除。
  **但 2.9 也落在区间内** —— 分开 2.9 与 3.0 的是原理图那对 200K/100K（即 `[REF]` 自身），
  没有独立测量就没有独立结论。**这是 verified 的最后一道硬门槛之一。**
- **`BSP_PIN_CHARGE_STAT`(IO3) 仍是 `[DOC]`**：满电时自检恒报 `chg1`，
  **无法证伪** —— 要放电到 4.0V 以下再插 USB 才测得出（0.85 板挂着同一条遗留）。
- rotation≠0 时的 GRAM 行为、`BSP_PIN_TP_INT`(IO48) 中断、`BSP_PIN_IMU_INT`(IO6) 中断。
  IMU 中断在 v0.15.0 后**仍是 `[DOC]`** —— 驱动走的是轮询，一次都没碰过 IO6。
  「姿态读得到」证不到「中断脚是这一根」，两者是不同的线。

## 4. 存疑与冲突

### 4.11 用重力当判据：一个不需要手册的 `[OK]`（v0.15.0）

本板此前的每一个 `[OK]` 都属于两类之一：**靠人的感官**（听见 1kHz、看见电平条起伏、
逐个按键判读），或**靠入档手册的期望值**（ES8311 的 0xFD/0xFE）。
两类都有代价：前者不能自动化，后者要先把 PDF 拿到手。

姿态传感器走出了第三条路。判据是：**静止物体受到的加速度是 1g。**

这句话不在任何一份 datasheet 里，它是个物理常量。于是：

| 假如出错的是 | 模长会怎样 |
|---|---|
| 寄存器起始地址猜错 | 读到的是别的寄存器，模长是随机值，落在 1g 附近的概率极低 |
| 量程/换算比例猜错 | 差一档就是 2 倍或 0.5 倍，不是 ±15% |
| 器件根本没在工作 | 全 0 或恒定值，模长为 0 或明显偏离 |
| 读到的是噪声 | 换个姿态模长会变 |

四种错法没有一种能产出「两个不同姿态下模长都是 1g」。实测正是如此：
姿态 A 模长 4042 LSB、姿态 B 3987 LSB，方向完全不同而模长都是 4096 的 ±3% 内。
`BSP_QMI8658_ACC_LSB_PER_G = 4096` 因此被钉死，标 `[OK]`。

**这个 `[OK]` 的边界必须写清楚，否则它会被读大：**

- 它证明「按 imu.cpp 那组配置写下去之后，比例是 4096 LSB/g」——
  这是端到端的实测结论，对整条链路成立。
- 它**不**证明 `CTRL2 = 0x23` 这个值的含义是「±8g」。实测答不了「寄存器叫什么」，
  只答得了「配成这样之后结果是什么」。imu.cpp 里那些寄存器名一律只是助记，
  改任何一个值都必须重新实测。
- 它**不**证明 0x6B 上那颗是 QMI8658。加速度计不止一种，会测重力的更不止一种。

> 这与 §4.7 那个错误的 `[OK]`（0x6A 单次扫描就标 `[OK]`）正好构成对照：
> 那次是**一次观测被当成结论**，这次是**两次不同条件下的观测互相印证，
> 且事先说得出「如果错了会长什么样」**。判据的强度不在于测了几次，
> 在于它能不能证伪。

### 4.10 资料对撞与已知空白补全（2026-08-06）

入仓的 8 份 PDF 及补取的原理图（`ESP32-S3-LCD-1.54-Schematic.pdf`）与现有 46 条来源对撞结果如下：

1. **电池分压比 (BSP_BAT_ADC_RATIO)**：
   - 之前：`bsp_pins.h` 里的 `3.0f` 标注为 `[DOC]` 且为照抄 0.85 的推定值。
   - 原理图确认（按文本坐标判读，不按阅读顺序，见 SOURCE_HARVESTING §3.2）：
     四个标签在页面上自上而下依次是 `R27 200K±1% (y=351.7)`、`BAT_ADC (y=341.5)`、
     `R32 100K±1% (y=334.3)`、`GND (y=316.7)`。即拓扑为
     **VBAT — R27(200K) — BAT_ADC 抽头 — R32(100K) — GND**：
     R27 是串在 VBAT 侧的上臂，R32 是接地的下臂。
   - 分压公式（上臂 R27、下臂 R32）：
     \(V_{BAT} = V_{ADC} \times \frac{R27 + R32}{R32} = V_{ADC} \times \frac{200K + 100K}{100K} = 3.0\)。
   - 结论：**`BSP_BAT_ADC_RATIO=3.0f` 得到原理图硬件电路的正式印证 (`[REF]`)，并非凭空推定。**
   - ⚠️ v0.9.1 首次写下这条时把两个电阻的上下臂记反了（写成「R32 上拉至 VBAT、
     R27 下拉至 GND」），公式又误用 R32 的阻值作分母，两处错误恰好抵消，
     结论数值仍是 3.0。v0.9.2 已按坐标复核并改正。**数值未变，变的是它的依据**——
     照原先那段文字重算会得到 1.5。

2. **背光 PWM 可调性 (BSP_PIN_LCD_BL)**：
   - 原理图确认：`LCD_BL` (GPIO46) 通过 10K 电阻 R8 连接 N-MOSFET Q1 (DMG1012T-7) 的栅极 (Gate)，控制 LCD 背光 LED_K 引脚接地。
   - 硬件机制：MOSFET 电子开关支持高频 switching，GPIO46 可直接配置 ESP32-S3 的 LEDC (PWM) 模块进行占空比调光。高电平为 100% 亮度。
   - 结论：**背光硬件上完全支持 PWM 调光 (`[REF]`)。**

3. **与 [OK] 实机验证值的冲突检查**：
   - 逐项核对原理图网络：`LCD_CS(IO21)`, `LCD_CLK(IO38)`, `LCD_DIN(IO39)`, `LCD_RST(IO40)`, `LCD_DC(IO45)`, `LCD_BL(IO46)`, `TP_SDA(IO42)`, `TP_SCL(IO41)`, `TP_RST(IO47)`, `KEY_MINUS(IO0)`, `KEY_PLUS(IO4)`, `KEY_PWR(IO5)` 均与原理图网络标号完全一致，**无任何冲突**。
   - 三条底线守住：没有因为原理图新增任何 `[OK]`，所有原理图结论记为 `[REF]`。

### 4.1 已撤回：v0.1.0 的「Wiki section 3」引脚（**屏幕不亮的直接原因**）

v0.1.0 记录 `SCLK=4 / CS=5 / MOSI=6 / DC=7 / RST=8 / BL=15`，§3 声称来源为「Wiki section 3」。

wiki 的 Pinout Definition 表实际写的是
`IO21 LCD_CS / IO38 LCD_CLK / IO39 LCD_DIN / IO40 LCD_RST / IO45 LCD_DC / IO46 LCD_BL`
—— **与 v0.1.0 记的那组数字没有一个对得上**。而 GPIO4 / GPIO5 在同一张表里是
`KEY_PLUS` / `KEY_PWR`，是按键。

所以 v0.1.0 的问题不是「来源不存在」，而是**引用了一个真实存在的来源，却写下了与它完全无关的数字**。

> ⚠️ v0.2.0–v0.6.0 期间本节把撤回理由写成「wiki 没有文本引脚表，那组数字无从核对」。
> 那个理由是错的，见 §4.8。撤回的**结论**始终成立，错的是给出的**依据**。

### 4.2 已撤回：模组型号

v0.1.0 的 `BSP_BOARD_MODULE = "ESP32-S3-PICO-1-N8R8"`（8MB Flash）无来源。
wiki 正文写的是 ESP32-S3R8、16MB 外置 Flash、8MB 堆叠 PSRAM，v0.2.0 按 wiki 更正，
`platformio.ini` 的 flash_size 与分区表同步改为 16MB。

### 4.3 音频 / SD / 电池：能力宏已置 1，但一项都没实测

> **v0.12.0 实机验证（2026-08-06，COM10）—— 本节标题已不再准确，保留原文以显示认知过程。**
>
> 下面那段「自检 Audio/Mic 两项即使全绿也证明不了 I2S 六根线接对了，
> 唯一判据是听见 1kHz 与电平条随说话起伏」**这次被当成判据真的执行了**，
> 结果是：
>
> - **听见了 1kHz** ⇒ `PA_CTRL`(IO7)、`I2S_MCLK/BCLK/LRCK`(IO8/9/10)、
>   `I2S_DOUT`(IO12) 五根线转 `[OK]`。同时 ES8311 的 chip-id 读出 0x8311，
>   与手册期望值一致 —— 身份与数据通路两件事同时落地。
> - **SD 6 次冷启动全部 `SDHC 29818MB rwOK`** ⇒ `IO13~IO18` 六根线转 `[OK]`。
>   最先两次开机报的 `sdmmc_init_ocr … 0x107` 不是接触不良，是**卡当时还没插**。
>   代码里那条 WARN 文案「挂载失败(未插卡?)」猜对了。
> - **`I2S_DIN`(IO11) 没有升级，仍是 `[DOC]`。** 本节反复强调的正是「放音与录音
>   是两组不同的线」，那么「听见声音」当然也证不到 DIN。自检 `Mic` 的 peak
>   在 10~83 之间非 0，只说明输入侧有数据在动 —— 底噪和串扰同样非 0。
>   电平条那一条判读**本轮作废**：指示时把电平条的位置说成了「屏幕顶部」，
>   而它实际画在 `y=200` 的底部（display.cpp `bsp_ui_bar`），
>   判读人看的是不是同一个东西无法确认。**判据说错了，回答就不能采信** ——
>   这与 §4.6 「责任在推断而不在来源」是同一类：错的不是观测者，是提问的方式。
> - **电池分压比仍是 `[REF]`**：实机 raw≈1370mV 证伪了 1.5（那样电池只有 2.06V，
>   板子起不来），但手边没有万用表，证不出 3.0 与 2.9 的差别。
>   **排除一个错误答案不等于测到了正确答案。**


**v0.9.0 更新**：`BSP_HAS_AUDIO_OUT/IN` 与 `BSP_HAS_SDCARD` 由 0 置 1
（`BSP_HAS_BATTERY`、`BSP_HAS_PWR_LATCH` 已在 v0.8.0 置 1）。
判据是 VERSIONING.md §2.1 的那一条：能力宏 = 「有此外设 **且 bsp_\* 接口已实现**」，
`audio.cpp` / `mic.cpp` / `sdcard.cpp` 三套接口这一版补齐了。

**必须与「验证过」区分开。** 这三项涉及的十二根线（IO7~IO18）全部还是 `[DOC]`，
只来自官方引脚表，一次实机都没跑过。能力宏是 1 只意味着「代码写完了」，
实机验证是 `verified` 的准入条件（VERSIONING.md §4），本板远未满足。

这里有一个具体的、容易骗过自己的陷阱：**自检里的 `Audio` / `Mic` 两项即使全绿，
也证明不了 I2S 六根线接对了。** 它们走的是 I2C（ES8311/ES7210 的应答与寄存器写入），
而音频数据走的是 I2S，两组线毫不相干。因此这两项被写死为 WARN，
唯一的升级判据是「听见那声 1kHz」和「电平条随说话起伏」。

**v0.7.0 记录**：官方板载资源清单已直接点名 NS4150B 功放、ES8311、ES7210、
QMI8658、TF 卡槽、MX1.25 锂电池接口，引脚表也给全了 IO7~IO12（音频）、
IO13~IO18（SD）、IO1/2/3（电池）。器件与引脚都不再是猜测，但当时接口全是空实现，
能力宏因此维持 0 —— 有引脚不等于有实现。

以下为 v0.6.0 及之前的记载，保留以显示认知过程：

---

v0.3.0 实机 I2C 扫描在 42/41 上找到四个地址：`0x18`、`0x40`、`0x6A`、`0x6B`。
结合官方示例目录里的 `01_i2s_audio`、`03_qmi8658_example`，`0x18`/`0x40` 高度疑似
ES8311/ES7210（与 0.85 板同款，地址一致），`0x6A`/`0x6B` 疑似 QMI8658。

**但身份是推断，不是证据** —— 没读任何一颗的 chip-id 寄存器。
`bsp_pins.h` 因此只定义 `BSP_I2C_ADDR_DEV0..3` 并标 `[OK]`：
「该地址上有设备应答」是实测事实，「它是 ES8311」不是。

`BSP_HAS_AUDIO_OUT/IN` 与 `BSP_HAS_SDCARD` 仍为 0，因为 I2S 与 SD 引脚一个都没取证，
且 `bsp_audio_*` 在本板是空实现 —— 能力宏置 1 的含义是「有此外设**且接口已实现**」。

### 4.4 仍需原理图核对的项

触摸中断脚是否需要上拉、rotation≠0 时的 GRAM 窗口行为。

> **`LCD_BL` 是否 PWM 可调：已解决（原理图）。** 电路是
> GPIO46 → R8 10K → Q1 (DMG1012T-7) 栅极 —— 标准的 MOSFET 栅极驱动，
> 接 LEDC 即可调光。
>
> `board.cpp` 仍走 `pinMode`+`digitalWrite`，**这是选择不做，不是做不了**。
> v0.11.1 已把那条注释的理由改过来 —— 理由变了注释就得变，
> 否则下一个人会以为这事还没查过。要不要上 LEDC 是产品决定，等实机回归时一起做。

### 4.5 触摸芯片确实存在，但 `BSP_HAS_TOUCH` 仍维持 0

v0.2.0 的 I2C 扫描找不到触摸芯片，原因是 `BSP_PIN_TP_RST`(GPIO47) 从未被驱动，
芯片一直处于复位状态。v0.3.0 拉低再拉高该脚后 **0x15 应答** —— 触摸芯片存在，
GPIO47 是复位脚这一点也随之坐实（转 `[OK]`）。

`BSP_HAS_TOUCH` 仍为 0：`bsp.h` 里至今没有任何触摸接口，能力宏置 1 的含义是
「有此外设**且接口已实现**」。写完驱动再改回 1，那是 MINOR ①。

同时 `BSP_PIN_TP_SDA/SCL` 改名为 `BSP_PIN_I2C_SDA/SCL` —— 这条总线上挂着五个器件，
把它叫「触摸总线」会误导后来者以为它是触摸专用的。

### 4.6 已撤回：KEY / PWR 的键位映射（**推断错，非来源错**）

v0.3.0 记 `BSP_PIN_BTN_KEY = 5`、`BSP_PIN_BTN_PWR = 4`，实机逐个按下证明**两者是反的**。

责任在推断而不在来源：官方示例 `02_button_example` 只写了
`PIN_INPUT1/2/3 = 0/5/4`，**从未说明哪个编号对应哪颗物理键**，
「PIN_INPUT2 就是 KEY」是当时补上去的假设，且这个假设当时没有被标注为假设。

这与 0.85 板是同款陷阱（那次是 Waveshare 文档直接把 KEY/PWR 写反），
说明**键位映射这一类参数不存在可信的文档来源，只能实机判读**。

另需注意：自检的 `Btn` 项在 v0.3.0 报的是 PASS。它只检查空闲电平全为高，
**结构上查不出两个键接反**。逻辑键↔物理键的对应只能靠逐个按下看
`bsp_button_monitor()` 的输出。

### 4.7 已撤回：`0x6A` 的 `[OK]`（**这是一个错误的 `[OK]`，不是错误的来源**）

v0.3.0 定义 `BSP_I2C_ADDR_DEV2 = 0x6A` 并标 `[OK]`，依据是 v0.2.0 那次开机扫描
报出的 `18 40 6A 6B`。**一次开机的一次扫描被直接当成了「实机验证通过」。**

v0.5.0 实机扫描结果是 `15 18 40 6B`，`miss:6A` —— 0x6A 不在。
且与 `0x15` 的出现呈反相关：

| 固件 | TP_RST 处理 | 扫描结果 |
|---|---|---|
| v0.2.0 | 从未驱动 | `18 40 6A 6B` |
| v0.3.0 | 拉高 + 等 100ms | `18 40 6A 6B` |
| v0.5.0 | 拉高 + 等 300ms | `15 18 40 6B` |

反相关的成因尚未查明，两种可能都还开着：
(a) 0x6A 本就不存在，此前是总线未稳时的伪应答；
(b) 触摸芯片就绪后改变了总线状态，使 0x6A 不再应答。
读 chip-id 之前无法定论。

**方法论教训**：`[OK]` 的门槛是「实机验证通过」，不是「实机出现过一次」。
自检因此改为三遍扫描，并把「中了但不是三遍全中」的地址单列为 `flaky` ——
时有时无的器件比干脆不在更危险，它会让下一次单次扫描重新把它标成 `[OK]`。

### 4.8 已撤回：「wiki 没有文本引脚表」这条关于**来源本身**的记载

v0.2.0 在 §2 写下：「Wiki 引脚定义表 —— 该小节的引脚映射只存在于图片中，
正文无表格，不能作为文本来源引用」，并以此作为 §4.1 的撤回依据。

**这条记载是错的。** wiki 的 Pinout Definition 是一张 48 行的完整文本表格，
逐行列出 GPIO ↔ LCD / SD Card / Codec / IMU / Other 的对应关系。
同页还有板载资源清单（点名 ES8311 / ES7210 / QMI8658 / NS4150B / TF 卡槽 /
锂电池接口）与「LCD and Its Controller」小节（点明 ST7789、GRAM 240x320）。

成因：抓取该页时工具返回「页面正文不含引脚表，映射只存在于图片中」，
**我把工具的一次失败当成了关于来源的事实，直接写进了真值档案。**
这比引脚写错更严重 —— 它污染的不是一个参数，而是「这份资料能不能用」的判断，
并因此把后续取证整体导向了官方示例代码这条更窄的路。

**教训**：抓取失败只能记为「未能获取」（§2 的本意），不能升格为
「该资料不存在此内容」。两者的区别就是「我没拿到」和「它没有」。

### 4.9 v0.7.0 交叉核对结果

官方引脚表与此前实机验证的全部 `[OK]` 项**逐行核对，无一冲突**：

| 参数 | 实机 | 官方表 |
|---|---|---|
| LCD CS / CLK / DIN / RST / DC / BL | 21/38/39/40/45/46 | 一致 |
| I2C SDA / SCL | 42 / 41 | 一致（表中 TP、CODEC、IMU 三者共用此行） |
| TP RST / INT | 47 / 48 | 一致 |
| BTN BOOT / KEY / PWR | 0 / 4 / 5 | 一致（官方名 KEY_MINUS / KEY_PLUS / KEY_PWR） |

同时从表中**新增**了此前完全空白的四组引脚：电池（IO1/2/3）、
音频（IO7~IO12）、IMU 中断（IO6）、SD 卡（IO13~IO18）。
这四组全部标 `[DOC]`，本板一项都没实测过。

## 5. 本板与 0.85 的结构性差异

- 240x240 ST7789 LCD + CST816 电容式触摸（0.85 是 128x128 GC9107 且无触摸）。
- 本板**没有** WS2812 RGB 灯（0.85 有）。官方引脚表里没有对应的行，
  `bsp_led_*` 因此保持空实现，`BSP_HAS_RGB_LED` 恒为 0。
- ~~无电源锁存、无电池分压 ADC，因此 `bsp_board_init()` 不需要抢先拉高锁存脚。~~
  **v0.7.0 撤回**：官方表明写 IO1 BAT_ADC / IO2 BAT_EN / IO3 CHG_STAT，
  三样都有。这句话是 v0.1.0 在没有引脚表时的推断，且写成了肯定句。
  现在 `bsp_board_init()` 第一句就是拉高 `BAT_EN`。
  （这条从 v0.7.0 一直挂到 v0.8.0 才被发现 —— 新事实入档时，
  **反向去搜旧档案里被它推翻的句子**，不然旧句子会一直活着。）
- LCD 与按键引脚与 0.85 板高度重合（SCLK/MOSI/DC/RST/CS/BL = 38/39/45/40/21/46）；
  v0.7.0 之后可以说得更狠：**音频六线、SD 六线、电池三线也与 0.85 完全同位**。
  两板疑似共用同一套 Waveshare ESP32-S3 布局，但这是巧合还是设计复用未经证实，
  改动时不要用一块板的实测结果去推断另一块。
  v0.9.0 的 `audio.cpp` / `mic.cpp` 是从 0.85 抄过来的，**抄的是代码，不是证据**。
