# [0.5.1] - 2026-08-07

**审查修正：收紧三处标记口径。无功能变化，无引脚值变化。**

**级别判定**：PATCH。三处都是**证据强度**问题，不是值错了。

### ① 排针三根 GPIO13/14/6：`[OK]` → `[REF]`

`test_exposed_pins()` 调的 `drive_readback(pin)` **驱动与读回的是同一根脚**，
只证明 SoC 内部 pad 与 GPIO 路径可用，**证不到信号出得了芯片、到得了 H3 排针**。
虚焊、断线、排针没焊上，这个测试全都是绿的。

判据不一致这件事在**同一份日志里就能看见**：

    [retest] UART continuity TX->RX=OPEN RX->TX=OPEN        <- 真的跨了两根脚
    [retest] GPIO readback ... HDR_13=OK HDR_14=OK HDR_6=OK <- 只在自己脚上打转

UART 因 continuity 为 OPEN 正确地留在 `[DOC]`；HDR 三根用更弱的证据却升到了 `[OK]`。
**待做**：H3 两脚短接，一根输出一根读 —— 与 UART continuity 同一手法。

### ② `BSP_LCD_BL_PWM`：`[OK]` → `[REF]`

证据是 `ledcWrite(..., 140)` 实物点亮。那证明**这一个占空比下灯是亮的**，
证不到「可调」—— 140/255 与全亮在肉眼下可能没有差别。
引脚 `BSP_PIN_LCD_BL` 本身维持 `[OK]`（灯确实亮了），拆成两行分别记。
**待做**：0→255 渐变扫描，看亮度是否连续。

### ③ `[OK]` 的理由必须与标记同一证据层

此前 `#define BSP_PIN_LCD_SCLK 12 // [OK] 原理图 LCD_CLK` —— 标记说「实机验证过」，
理由却写着原理图。`bsp_pins.h` 是唯一真值来源，只读它的人无从知道实机验到了什么。
现已全部换成实机判据（「实物点亮并可重画校准图」「SDHC 29827MB rwOK」等），
并同步进 SOURCES.md §3 的说明列。

> **来源列与标记不是一回事**，这一版在 SOURCES §3 抬头写明了：
> 来源列记「值最初从哪抄来」，标记记「凭什么可以信它」。
> 一根脚完全可以来源是原理图、标记是 `[OK]`。两列各说各的。

### ④ LCD 可视几何 320x240 标为**存疑待复测**

「RAW swapped 模式满屏无黑带」这条观察**分不开**两种情况：
(A) 窗口正确、真是 320 宽；(B) 窗口设大了、超出部分被物理裁掉 ——
后者屏幕上照样填满、照样没有黑带。而本板屏幕资料为 1.14 吋 135x240，
物理上显示不出 320 个像素列。

**判据**：0/20/40…320 编号刻度图，看最右侧能读到第几个数字。
**结果出来前，不要把「可视 320x240」当事实交给下游。**

# [0.5.0] - 2026-08-07

首次接入 ESP32-S3-GEEK 实物（COM11，MAC `8c:fd:49:93:77:f0`）并完成基础自检。

### 实物确认

- USB CDC/JTAG 可烧录、可串口监视。
- esptool 确认 ESP32-S3R2、2MB embedded PSRAM、16MB Flash；固件运行时也确认 `flash 16.0MB psram 2.0MB`。
- LCD 点亮并完成窗口实测：`MADCTL=0x70` 下可视写入窗口需使用 `CASET 0..319 / RASET 0..239`。
  资料中的 `LCD_WIDTH=135` / `LCD_HEIGHT=240` / offset(52,40) 是官方 demo 的底层/画布组合，不能直接作为本仓库 BSP 的最终可视窗口。
- TF 卡走 HSPI 挂载成功，并完成小文件写入/读取：`SDHC 29827MB rwOK`。
- BOOT(GPIO0) 实物确认 DOWN/UP 边沿，可触发 LCD 校准图和外接接口重测。
- 外接 GPIO 级 readback：I2C_SDA16、I2C_SCL17、UART_TX43、UART_RX44、HDR13、HDR14、HDR6 全部 OK。
- GPIO6 ADC 能读到近 0V 与悬空/外部状态变化。
- Wi-Fi 扫描成功。
- 新增 `board_profile.json`，供具体应用项目读取 GEEK 的能力、证据和暂缓项；它是机器可读摘要，不是独立真值来源。

### 暂缓

- UART 排针 loopback：用户当前只插杜邦线，未形成 TX/RX 短接；continuity 为 OPEN，不判 FAIL。
- I2C 排针：未接已知 I2C 目标，扫描为空，不判 FAIL。
- GPIO13 与 FSPI 默认 MISO 的外部干扰测试暂缓。
- 背光只确认可点亮，亮度阶梯未细测。

### 验证基线

见 `baseline/selftest_geek.log`：当前结果为 `7 PASS / 4 WARN / 0 FAIL`。

# [0.4.0] - 2026-08-06

取 ST7789P3 数据手册（Resources 页现成直链，一条 curl）。
v0.2.0 起记在「未能获取」的那一条已消。

**级别判定**：MINOR ③（可信度提升且**值未变**：`[DOC]` → `[REF]`）。

### 可信度提升（值未变）

- `BSP_LCD_MEM_W` = 240、`BSP_LCD_MEM_H` = 320 由 `[DOC] 推定` 升为 `[REF]`：
  ST7789P3 Datasheet 的 Features 一节印着
  `Frame Memory Size: 240 x 320 x 18-bit = 1,382,400 bits`。
  此前这两个值只是「ST7789 系列一般是 240x320」的推定，注释里自己写着「本板未检验」。

  GRAM 写错的症状是**整屏错位而非编译失败**（v0.2.0 CHANGELOG 已记），
  所以这两个值从推定变成手册背书是有分量的。

### 未验证 / 遗留

- **偏移 52/40 仍只有官方示例一个来源。** 这不是手册没查到 ——
  偏移是**面板贴合参数，本来就不在驱动 IC 手册里**：
  ST7789P3 的 GRAM 是 240x320，本板屏是 135x240，
  「这块 135x240 的可视区落在 GRAM 的哪个角上」由模组厂决定，不由 IC 决定。
  v0.2.1 把它和 GRAM 并列记成同一条缺口，是把两个性质不同的问题混在了一起。
  **手册只能解决其中一半，而且是本来就该由它解决的那一半。**
- ST7789P3 手册 276 页，本轮只判读 Features，寄存器章节未通读。
- 无实物，全表无一 `[OK]`，成熟度维持 `draft`。
- 背光与 TF 卡驱动仍未实现，`BSP_HAS_BACKLIGHT` / `BSP_HAS_SDCARD` 维持 0（见 v0.3.0）。

# [0.3.0] - 2026-08-06

**级别判定：本应 MAJOR ④（能力宏由 1 降为 0），因 draft 降为 MINOR，见 VERSIONING.md §3.1.1。**

`BSP_HAS_BACKLIGHT` 与 `BSP_HAS_SDCARD` 由 1 降为 0。检出者是
`tools/check_status_sync.py` 新增的 R6。

### 撤回

| 参数 | 旧值 | 新值 | 撤回理由 |
|---|---|---|---|
| BSP_HAS_BACKLIGHT | 1 | 0 | `boards/geek/` 下没有任何 `bsp_backlight*` 函数定义 |
| BSP_HAS_SDCARD | 1 | 0 | `boards/geek/` 下没有任何 `bsp_sd_*` 函数定义 |

**这两条属于「推断错」，不是「来源错」。** 资料本身没有问题：原理图与官方示例
都证实板载 `LCD_BL`(GPIO7) 与 TF 卡座确实存在，v0.2.0 登记的引脚值也都对。
错在我们在「板上有这个外设」之上，补了一条未标注的假设 ——「所以能力宏该置 1」。

按 VERSIONING.md §2.1，能力宏 =1 的含义是「有此外设**且** `bsp_*` 接口已实现」。
`geek/board.cpp` 整片是空桩，两个接口族一个都不存在。能力宏是给上层代码看的承诺，
上层会据此去调一个不存在的接口 —— 而这不会有任何编译期信号，因为它压根不会被调到。

与 `amoled_206` v0.3.0 的 `BSP_HAS_TOUCH` 是同一个错误：那次是取证确认了触摸 IC
型号（FT3168）之后顺手认定「这块板有触摸」。**取证到型号不等于有支持**，
**有外设也不等于有支持** —— 已写进 SOURCE_HARVESTING.md §4.7。

### 防范

`check_status_sync.py` 新增 R6：`BSP_HAS_X=1` ⇒ `boards/<id>/` 下必须存在
对应的 `bsp_x_*` 函数定义。这个错误此前已连出三次（amoled_206 一次、本板两次），
靠人守显然守不住。

R6 的已知边界：**它不检查符号是不是空桩。** 本板 `BSP_HAS_DISPLAY=1` 而
`bsp_ui_*` 全是 `{}`，R6 照样放行。要不要把骨架板的 DISPLAY 也降到 0
是另一个决定，没有塞进这条规则。

### 未验证 / 遗留

- 背光与 TF 卡驱动均未实现。写出来之后两个宏各自升回 1（MINOR ①）。
- 无实物，全表无一 `[OK]`，成熟度维持 `draft`。

# [0.2.0] - 2026-08-06

**级别判定：本应 MAJOR ②（引脚值修正），因 draft 降为 MINOR，见 VERSIONING.md §3.1.1。**

以官方原理图 ESP32-S3-GEEK V1.1 为基准重建全部引脚。原理图与官方示例代码
（`ESP32-S3-GEEK-Demo.zip`）两个独立一手来源在 LCD 与 SD 两组上逐脚吻合。

### 撤回

| 参数 | 旧值 | 新值 | 撤回理由 |
|---|---|---|---|
| BSP_PIN_LCD_SCLK | 7 | 12 | 7 在原理图上是 LCD_BL |
| BSP_PIN_LCD_MOSI | 6 | 11 | 6 在原理图上是 H3 排针第 3 脚，是给用户用的 |
| BSP_PIN_LCD_BL | 11 | 7 | 与 SCLK 互换 |
| BSP_PIN_BTN_KEY0 | 36 | **删除** | 36 是 SD_SCK；本板板载资源清单里只有 BOOT 一个键 |

`BSP_PIN_LCD_DC=8` / `LCD_RST=9` / `LCD_CS=10` / `BTN_BOOT=0` 四项与原理图一致，值未变。

**这四条属于「推断错」，不是「来源错」。** v0.1.0 的 9 个宏全部注为
「[DOC] Wiki Hardware Pinout」，而六个 wiki 子页面全文抽取后确认：
**不存在名为 "Hardware Pinout" 的章节**。也就是说这些值既非抄自 wiki，
也非抄自任何登记过的资料 —— 来源标注本身是虚构的。

与 `touch_lcd_154` v0.1.0 是同一模式的加重版：那次是「引用了真实来源却写下
与它无关的数字」，这次连被引用的来源都不存在。防范手段也因此不同 ——
`tools/check_status_sync.py` 的 R2/R3 只能比对 SOURCES.md 与 bsp_pins.h 是否自洽，
**查不出「两边一致地引用了一个不存在的章节」**。唯一的解法是取一手设计资料
（原理图）做外部对撞，这次做的就是这件事。

`BSP_PIN_BTN_KEY0=36` 是这批错误里最危险的一个：36 同时是 TF 卡的 SCK。
按 draft 阶段「不要基于它做应用开发」的约定，尚未造成实际损害。

### 新增

- LCD 几何：`BSP_LCD_W/H`(135/240)、`MEM_W/H`(240/320)、`OFFSET_X/Y`(52/40)、
  `INVERT`(true, 0x21 INVON)、`MADCTL`(0x70) —— 全部取自官方示例 `LCD_Driver.cpp`。
  屏 135x240 而 GRAM 240x320，**偏移写错的症状是整屏错位而非编译失败**。
- TF 卡（SPI 模式）：`SD_CLK`36 / `SD_MOSI`35 / `SD_MISO`37 / `SD_CS`34，
  `BSP_SD_SPI_HOST=SPI3_HOST`。原理图 + 示例头部注释 + 示例 `#define` 三处吻合。
  另登记 SDIO 别名 D1=33 / D2=38，防止将来误配。
- 两条 SPI 总线的归属：LCD 走 FSPI(`SPI2_HOST`)，TF 卡走 HSPI(`SPI3_HOST`)。
- 对外排针：I2C 16/17、UART 43/44、GPIO 13/14/6 —— 本板作为「调试棒」的存在意义所在，
  v0.1.0 完全空白。
- `BSP_LCD_BL_PWM=1`：背光经 R2/R3 + SS8050 三极管驱动，示例用 `analogWrite` 调光。

### 变更

- `docs/SOURCES.md` 重写：10 项已获取资料全部登记本地路径，新增 §4.1~§4.5 五条存疑。
- `docs/hardware_config.md` 从占位的「未测」两字扩为完整验证总表 + 拿到实物后的判读顺序。
- 新增 `docs/refs/`：原理图 PDF、示例代码 4 个文件、6 页 wiki 正文抽取、5 张判读用图。

### 未验证 / 遗留

- **全部**。本板无实物，全表无一 `[OK]`，永远停在 v0.x。
- `ST7789P3` 数据手册未取（Resources 页有直链）。主页规格表写的是 `ST7789`，
  两个型号是否同物未判，可能影响初始化序列。
- SPI 时钟频率无来源：官方示例用 Arduino 默认值，未显式设置。本仓库因此不定义
  `BSP_LCD_SPI_FREQ`，宁可缺失也不编造。
- 排针第 1 脚的物理方向、TF 卡座朝向 —— 需实物照片。
- `board.cpp` 仍是全空实现。能力宏 `BSP_HAS_DISPLAY/BACKLIGHT/SDCARD=1` 目前只表示
  「有此外设 + 引脚已取证」，不表示接口已实现。

# [0.1.0] - 2026-08-05
- 骨架建立 (draft)
