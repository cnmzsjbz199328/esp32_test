#include "imu.h"
#include "bsp_pins.h"

#include <Wire.h>
#include <math.h>
#include <string.h>

/* ── 寄存器 ────────────────────────────────────────────────
 * ⚠️ **这组地址没有入档手册背书。** QMI8658 的 datasheet 至今未取得
 * （SOURCES.md §2），下面的偏移来自移植时的推定，唯一的背书是 v0.15.0
 * 的实机结果：按这组地址配置后，从 REG_ACC_X 读出的三轴模长在两个不同
 * 姿态下都落在 1g（0.99g / 0.97g）。
 *
 * 这条背书能证什么、不能证什么，必须分清：
 *   能证 —— 「写这几个寄存器 + 从 0x35 读六个字节」这条链路整体有效，
 *            且加速度换算比例是 4096 LSB/g。这是端到端的实测，与手册无关。
 *   不能证 —— 每个寄存器各自叫什么名字、每个 bit 的含义。
 *            比如 CTRL2 = 0x23 究竟选中了 ±8g 还是别的量程，实测答不了；
 *            实测答的是「配成这样之后，比例就是 4096 LSB/g」。
 * 所以下面的名字一律只是助记，改任何一个值都必须重新实测，不能靠推。
 */
#define QMI_REG_WHOAMI      0x00   /* 助记名；未经手册核对 */
#define QMI_REG_REVISION    0x01   /* 助记名；未经手册核对 */
#define QMI_REG_CTRL1       0x02
#define QMI_REG_CTRL2       0x03   /* 加速度计量程 / ODR */
#define QMI_REG_CTRL3       0x04   /* 陀螺仪量程 / ODR */
#define QMI_REG_CTRL7       0x08   /* 使能位 */
#define QMI_REG_TEMP        0x33
#define QMI_REG_ACC_X       0x35   /* 起始，连续 12 字节 = 加速度3轴 + 角速度3轴，小端 */

#define QMI_CTRL1_VALUE     0x60   /* 地址自增，小端 */
#define QMI_CTRL2_VALUE     0x23
#define QMI_CTRL3_VALUE     0x53
#define QMI_CTRL7_VALUE     0x03   /* 加速度计 + 陀螺仪同时使能 */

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
