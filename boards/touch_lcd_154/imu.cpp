#include "imu.h"
#include "bsp_pins.h"

#include <Wire.h>
#include <math.h>
#include <string.h>

/* ── 寄存器 ────────────────────────────────────────────────
 * 来源：QMI8658C Datasheet（QST, Rev 0.6, 63 页），入仓于
 * archive/touch_lcd_154/QMI8658C.pdf，直链在官方 Resources 子页第 2 页。
 * 引用的表：Table 20（寄存器总表）、Table 23（通用寄存器）、
 * Table 24（配置寄存器）、Table 27（数据输出寄存器）、Table 7（灵敏度）。
 *
 * v0.15.0 写这组值时手册还没入档，六条全是推定，唯一的背书是
 * 「配成这样能读出 1g」。v0.16.0 手册到位后逐条核对，**无一处需要修正**。
 * 但这不追认当初那句话是多余的：实测能证「配成这样之后结果是什么」，
 * 证不了「这个 bit 叫什么」。两件事现在都有据了，名字才不再只是助记。
 */
#define QMI_REG_WHOAMI      0x00   /* Table 23：期望值 0x05 */
#define QMI_REG_REVISION    0x01   /* ⚠️ 手册自相矛盾，不可用作身份判据，见 SOURCES §4.12 */
#define QMI_REG_CTRL1       0x02   /* Table 24：SPI 接口设置与地址自增 */
#define QMI_REG_CTRL2       0x03   /* Table 24：加速度计 aFS<6:4> / aODR<3:0> */
#define QMI_REG_CTRL3       0x04   /* Table 24：陀螺仪 gFS<6:4> / gODR<3:0> */
#define QMI_REG_CTRL7       0x08   /* Table 24：bit0 aEN、bit1 gEN */
#define QMI_REG_TEMP        0x33   /* Table 27：TEMP_L@0x33 / TEMP_H@0x34 */
#define QMI_REG_ACC_X       0x35   /* Table 27：AX_L@0x35 … GZ_H@0x40，连续 12 字节，小端二补码 */

/* 每个值的每一位现在都能对到手册的表：
 *   CTRL1 = 0x60 → bit6 ADDR_AI = 1（地址自增，rd() 一次连读 12 字节的前提）
 *                   bit5 SPI_BE  = 1（只影响 SPI 读，本板走 I2C，无关）
 *   CTRL2 = 0x23 → aFS = 010 = ±8 g（⇒ 4096 LSB/g，Table 7）；aODR = 0011 = 1000 Hz
 *   CTRL3 = 0x53 → gFS = 101 = ±512 dps（⇒ 64 LSB/dps）；    gODR = 0011 = 1000 Hz
 *   CTRL7 = 0x03 → aEN = 1, gEN = 1（加速度计 + 陀螺仪同时使能）
 * 改任何一个值，必须同步改 bsp_pins.h 里对应的换算比例宏 —— 那两处是一体的。 */
#define QMI_CTRL1_VALUE     0x60
#define QMI_CTRL2_VALUE     0x23
#define QMI_CTRL3_VALUE     0x53
#define QMI_CTRL7_VALUE     0x03

static bool s_ready = false;

static bool rd(uint8_t reg, uint8_t* buf, size_t n)
{
    Wire.beginTransmission(BSP_QMI8658_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((int)BSP_QMI8658_ADDR, (int)n) != (int)n) return false;
    for (size_t i = 0; i < n; i++) buf[i] = Wire.read();
    return true;
}

static bool wr(uint8_t reg, uint8_t val)
{
    Wire.beginTransmission(BSP_QMI8658_ADDR);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission() == 0;
}

static inline int16_t le16(const uint8_t* p)
{
    return (int16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

bool bsp_imu_init(void)
{
    if (s_ready) return true;

    /* 幂等：audio.cpp 与 test_i2c() 也各调一次，Arduino 的 Wire 允许重复 begin */
    Wire.begin(BSP_PIN_I2C_SDA, BSP_PIN_I2C_SCL, BSP_I2C_FREQ);

    Wire.beginTransmission(BSP_QMI8658_ADDR);
    if (Wire.endTransmission() != 0) return false;      /* 地址上没人，别往下配 */

    if (!wr(QMI_REG_CTRL1, QMI_CTRL1_VALUE)) return false;
    if (!wr(QMI_REG_CTRL2, QMI_CTRL2_VALUE)) return false;
    if (!wr(QMI_REG_CTRL3, QMI_CTRL3_VALUE)) return false;
    if (!wr(QMI_REG_CTRL7, QMI_CTRL7_VALUE)) return false;

    /* 配置写下去到第一组有效数据之间需要时间。没有手册给的建立时间，
     * 这个 200ms 是实测「够用」的经验值，不是手册值。 */
    delay(200);

    s_ready = true;
    return true;
}

bool bsp_imu_ready(void) { return s_ready; }

bool bsp_imu_read(bsp_imu_raw_t* out)
{
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    if (!s_ready) return false;

    uint8_t b[12];
    if (!rd(QMI_REG_ACC_X, b, sizeof(b))) return false;

    out->ax = le16(b + 0);
    out->ay = le16(b + 2);
    out->az = le16(b + 4);
    out->gx = le16(b + 6);
    out->gy = le16(b + 8);
    out->gz = le16(b + 10);

    uint8_t t[2];
    if (rd(QMI_REG_TEMP, t, sizeof(t))) out->temp = le16(t);

    return true;
}

bool bsp_imu_chip_ids(uint8_t* id0, uint8_t* id1)
{
    uint8_t d[2];
    if (!rd(QMI_REG_WHOAMI, d, sizeof(d))) return false;
    if (id0) *id0 = d[0];
    if (id1) *id1 = d[1];
    return true;
}

uint32_t bsp_imu_accel_mg(uint8_t samples)
{
    if (!s_ready || samples == 0) return 0;

    /* 先对**向量**求平均再取模，不是对每次的模长求平均。
     * 两者在静止时几乎一样，在晃动时差别很大：前者会因方向抵消而偏小
     * （于是判成 WARN，正确地反映「这次读数不可信」），后者会把晃动
     * 当成更大的重力，反而更容易蒙混过关。 */
    int32_t sx = 0, sy = 0, sz = 0;
    int      n  = 0;

    for (uint8_t i = 0; i < samples; i++) {
        bsp_imu_raw_t r;
        if (bsp_imu_read(&r)) {
            sx += r.ax; sy += r.ay; sz += r.az;
            n++;
        }
        delay(5);
    }
    if (n == 0) return 0;

    const float ax = (float)sx / n;
    const float ay = (float)sy / n;
    const float az = (float)sz / n;
    const float mag = sqrtf(ax * ax + ay * ay + az * az);

    return (uint32_t)(mag * 1000.0f / (float)BSP_QMI8658_ACC_LSB_PER_G + 0.5f);
}
