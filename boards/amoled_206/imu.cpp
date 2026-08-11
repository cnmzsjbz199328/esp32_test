#include "imu.h"
#include "bsp_pins.h"

#include <Wire.h>
#include <math.h>
#include <string.h>

#define QMI_REG_WHOAMI      0x00
#define QMI_REG_REVISION    0x01
#define QMI_REG_CTRL1       0x02
#define QMI_REG_CTRL2       0x03
#define QMI_REG_CTRL3       0x04
#define QMI_REG_CTRL7       0x08
#define QMI_REG_TEMP        0x33
#define QMI_REG_ACC_X       0x35

/* CTRL1: address auto-increment. CTRL2: +/-8g, 1000Hz.
 * CTRL3: +/-512dps, 1000Hz. CTRL7: accel + gyro enable. */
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

    Wire.begin(BSP_PIN_I2C_SDA, BSP_PIN_I2C_SCL, BSP_I2C_FREQ);
    Wire.beginTransmission(BSP_QMI8658_ADDR);
    if (Wire.endTransmission() != 0) return false;

    if (!wr(QMI_REG_CTRL1, QMI_CTRL1_VALUE)) return false;
    if (!wr(QMI_REG_CTRL2, QMI_CTRL2_VALUE)) return false;
    if (!wr(QMI_REG_CTRL3, QMI_CTRL3_VALUE)) return false;
    if (!wr(QMI_REG_CTRL7, QMI_CTRL7_VALUE)) return false;
    delay(200);

    s_ready = true;
    return true;
}

bool bsp_imu_ready(void)
{
    return s_ready;
}

bool bsp_imu_read(bsp_imu_raw_t* out)
{
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    if (!s_ready) return false;

    uint8_t b[12] = {0};
    if (!rd(QMI_REG_ACC_X, b, sizeof(b))) return false;

    out->ax = le16(b + 0);
    out->ay = le16(b + 2);
    out->az = le16(b + 4);
    out->gx = le16(b + 6);
    out->gy = le16(b + 8);
    out->gz = le16(b + 10);

    uint8_t t[2] = {0};
    if (rd(QMI_REG_TEMP, t, sizeof(t))) out->temp = le16(t);
    return true;
}

bool bsp_imu_chip_ids(uint8_t* id0, uint8_t* id1)
{
    uint8_t d[2] = {0};
    if (!rd(QMI_REG_WHOAMI, d, sizeof(d))) return false;
    if (id0) *id0 = d[0];
    if (id1) *id1 = d[1];
    return true;
}

uint32_t bsp_imu_accel_mg(uint8_t samples)
{
    if (!s_ready || samples == 0) return 0;

    int32_t sx = 0, sy = 0, sz = 0;
    int n = 0;
    for (uint8_t i = 0; i < samples; i++) {
        bsp_imu_raw_t r;
        if (bsp_imu_read(&r)) {
            sx += r.ax;
            sy += r.ay;
            sz += r.az;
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
