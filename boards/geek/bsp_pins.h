/**
 * bsp_pins.h — Waveshare ESP32-S3-GEEK 引脚与硬件参数总表
 *
 * 这是本板唯一的引脚真值来源。新写任何代码都从这里取值，不要再抄文档。
 *
 * 【状态标记】
 *   [OK]     实机烧录验证通过，可直接信任
 *   [REF]    来自官方原理图 或 官方示例代码（两者均为一手设计资料）
 *   [DOC]    仅来自 wiki 正文 / 外壳丝印图，未与原理图交叉核对
 *
 * v0.2.0 起本表以**官方原理图 ESP32-S3-GEEK V1.1** 为基准重建
 * （docs/refs/ESP32-S3-GEEK-Schematic1.pdf）。LCD 与 SD 两组引脚同时得到
 * 原理图与官方示例代码两个独立来源的印证，逐个吻合。
 *
 * ⚠️ v0.1.0 的 LCD_SCLK/MOSI/BL 三个值与 BTN_KEY0 已撤回，理由见 CHANGELOG。
 */
#pragma once

#include <driver/spi_master.h>

// ============================================================================
// LCD — ST7789(P3) SPI，4 线 SPI，只写不读
// 原理图 U2↔LCD1 网络表逐行给出 6 条网络对应的 GPIO；官方示例 DEV_Config
// 独立给出 RST/DC/CS/BL 四个，与原理图完全一致。
// CLK/MOSI 示例中未显式声明 —— 它调 SPI.begin() 走 ESP32-S3 Arduino 的
// FSPI 默认脚(SCK=12/MOSI=11)，恰好等于原理图的 LCD_CLK/LCD_MOSI。
// ============================================================================
#define BSP_PIN_LCD_SCLK    12   // [OK] 实物点亮并可重画校准图，显示链路整体验证
#define BSP_PIN_LCD_MOSI    11   // [OK] 实物点亮并可重画校准图，显示链路整体验证
#define BSP_PIN_LCD_MISO    -1   // [OK] 只写不接，实机无需读回
#define BSP_PIN_LCD_DC      8    // [OK] 实物点亮并可重画校准图，显示链路整体验证
#define BSP_PIN_LCD_RST     9    // [OK] 实物点亮并可重画校准图，显示链路整体验证
#define BSP_PIN_LCD_CS      10   // [OK] 实物点亮并可重画校准图，显示链路整体验证
#define BSP_PIN_LCD_BL      7    // [OK] ledcWrite(140) 实物屏幕点亮

// 背光经 R2(1K)/R3(10K) 驱动 SS8050 三极管拉 LEDK，高电平点亮；
// 示例用 analogWrite(DEV_BL_PIN, 0..255) 调光，初值 140。
#define BSP_LCD_BL_PWM      1    // [REF] 单点 duty=140 亮，亮度阶梯未观察

// LCD 走 Arduino 默认 SPI 对象（S3 上是 FSPI = SPI2_HOST）；
// SD 卡在示例里显式用 SPIClass(HSPI) = SPI3_HOST，两条总线分开。
#define BSP_LCD_SPI_HOST    SPI2_HOST // [REF] 示例走默认 SPI 对象，S3 上即 FSPI

// --- ST7789 面板/GRAM 几何 ---
// 控制器 GRAM 240x320，屏 135x240，因此必须加偏移，否则整屏错位。
//
// ⚠️ **偏移的名字与实际轴是反的。** MADCTL 0x70 置了 MV（行列交换），
//    所以 OFFSET_X 加在 **raw-y**（CASET 之外那根轴）上，OFFSET_Y 加在 **raw-x** 上。
//    照名字直接用必错。实测可视窗口：raw-x [40,279]（240 列）、raw-y [53,187]（135 行）。
#define BSP_LCD_W           135  // [REF] 示例 LCD_WIDTH
#define BSP_LCD_H           240  // [REF] 示例 LCD_HEIGHT
#define BSP_LCD_MEM_W       240  // [REF] ST7789P3 Datasheet: Frame Memory Size 240 x 320 x 18-bit
#define BSP_LCD_MEM_H       320  // [REF] ST7789P3 Datasheet: Frame Memory Size 240 x 320 x 18-bit
// ⚠️ 曾经是 52（[REF] 抄自示例 Xstart+52），**实测证伪：真值 53**。
//    两批盲测一致（顺序 #1/#2、逐次与批量两种应答方式）：
//    raw-y 52 不可见、53 可见、187 可见、188 不可见 => 可视 [53,187] 正好 135 行。
//    52 会让整幅图上移一行，且症状是「边缘少一行」——
//    肉眼几乎看不出来，正因如此它挂着 [REF] 活过了多个版本。
//    日志：baseline/geek_offset_probe_e.log、geek_offset_probe_e_batch2.log
#define BSP_LCD_OFFSET_X    53   // [OK] 实测 raw-y 可视区 [53,187]，两批盲测一致
#define BSP_LCD_OFFSET_Y    40   // [OK] 实测 raw-x 可视区 [40,279]，两批盲测一致
#define BSP_LCD_INVERT      true // [REF] 示例 LCD_Init 发 0x21 INVON
#define BSP_LCD_MADCTL      0x70 // [REF] 示例 LCD_Init 发 0x36 = 0x70

// ============================================================================
// Micro SD (TF) — SPI 模式，独立于 LCD 的第二条 SPI 总线
// 原理图 TF1 同时引出 SPI 名与 SDIO 名；官方示例 07_SD_Test 的头部注释
// 与 #define 又各给一遍，三处吻合。
// ============================================================================
#define BSP_PIN_SD_CLK      36   // [OK] 实物 SDHC 29827MB rwOK，小文件写入读回比对通过
#define BSP_PIN_SD_MOSI     35   // [OK] 实物 SDHC 29827MB rwOK，小文件写入读回比对通过
#define BSP_PIN_SD_MISO     37   // [OK] 实物 SDHC 29827MB rwOK，小文件写入读回比对通过
#define BSP_PIN_SD_CS       34   // [OK] 实物 SDHC 29827MB rwOK，小文件写入读回比对通过
#define BSP_SD_SPI_HOST     SPI3_HOST // [OK] 随 SD 读写整体验证

// 同一物理卡座的 4-bit SDIO 别名，本仓库未使用，登记以防将来误配：
// SDIO_SCK=36 CMD=35 D0=37 D1=33 D2=38 D3=34
#define BSP_PIN_SD_SDIO_D1  33   // [REF] 原理图 SDIO_D1，SPI 模式下未用
#define BSP_PIN_SD_SDIO_D2  38   // [REF] 原理图 SDIO_D2，SPI 模式下未用

// ============================================================================
// 对外接口排针（本板的存在意义：给别的板当调试棒）
// 原理图 H1/H2/H3 三个排针的网络已确认；SDA/SCL 的**方向归属**只有外壳
// 丝印图说了算（原理图那侧只写 GPIO16/GPIO17，没写谁是 SDA）。
// ============================================================================
#define BSP_PIN_I2C_SDA     16   // [DOC] 外壳丝印 SDA 16，原理图仅示 H1 接 GPIO16
#define BSP_PIN_I2C_SCL     17   // [DOC] 外壳丝印 SCL 17，原理图仅示 H1 接 GPIO17

#define BSP_PIN_UART_TX     43   // [DOC] 外壳丝印 TX 43，原理图 H2 接 U0TXD
#define BSP_PIN_UART_RX     44   // [DOC] 外壳丝印 RX 44，原理图 H2 接 U0RXD

#define BSP_PIN_HDR_GPIO0   13   // [REF] pad readback OK，排针连通性待跨脚短接
#define BSP_PIN_HDR_GPIO1   14   // [REF] pad readback OK，排针连通性待跨脚短接
#define BSP_PIN_HDR_GPIO2   6    // [REF] pad readback OK，排针连通性待跨脚短接

// ⚠️ GPIO13 冲突：它既是 H3 排针第 1 脚，又是 ESP32-S3 Arduino FSPI 的默认
//    MISO。SPI.begin() 无参调用会把 GPIO13 占为 MISO —— 官方示例正是这么写的。
//    本板 LCD 不需要 MISO，若要用排针的 GPIO13，必须显式 SPI.begin(12,-1,11,-1)。

// ============================================================================
// 按键 —— 全板只有一个
// 原理图 Key1 接 GPIO0；板载资源清单第 8 项也只列出 "BOOT button"。
// ============================================================================
#define BSP_PIN_BTN_BOOT    0    // [OK] 实测 [btn] BOOT DOWN/UP
