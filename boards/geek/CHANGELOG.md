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
