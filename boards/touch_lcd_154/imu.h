#pragma once
#include <Arduino.h>

/* 姿态链路：0x6B 上的六轴（三轴加速度 + 三轴陀螺），官方板载清单称其为 QMI8658。
 *
 * ⚠️ 硬约束：与 CST816 / ES8311 / ES7210 共用 IO42/IO41 这条 I2C 总线
 * （bsp_pins.h 的 BSP_PIN_I2C_SDA/SCL）。本模块自己调 Wire.begin()，幂等，
 * 与 audio.cpp / test_i2c() 谁先谁后都不影响。
 *
 * ⚠️ **本模块不做器件身份判定。** bsp_imu_chip_ids() 只把 0x00/0x01 两个字节
 * 原样交出去，不与任何期望值比较 —— QMI8658 的 datasheet 至今没有入档
 * （docs/SOURCES.md §2），没有期望值就没有判据。这与 v0.11.0 之前的 ES8311
 * 是同一种处境：那时 chip-id 也只打印、不判定，直到手册入档才升级为判定。
 * 拿记忆里的数当期望值去判 PASS，是 SOURCES §4.7 那个错误的 [OK] 换个形式再犯。
 *
 * 那么这一层还能判什么？—— **重力。** 静止时三轴加速度的模长必须是 1g，
 * 这条判据不依赖任何手册：它同时校验寄存器映射、量程换算与器件是否真在工作，
 * 而且不可能靠巧合蒙对（映射错了模长不会恰好落在 1g，换个姿态更不会还是 1g）。
 * 详见 bsp_pins.h 的 BSP_QMI8658_ACC_LSB_PER_G 与 SOURCES.md §4.11。
 */

typedef struct {
    int16_t ax, ay, az;   /* 加速度原始 LSB，换算见 BSP_QMI8658_ACC_LSB_PER_G */
    int16_t gx, gy, gz;   /* 角速度原始 LSB，量程未标定，仅用于判断「在不在动」 */
    int16_t temp;         /* 温度原始值，未标定 */
} bsp_imu_raw_t;

/* 上电配置加速度计 + 陀螺仪。幂等：已就绪时直接返回 true。 */
bool bsp_imu_init(void);
bool bsp_imu_ready(void);

/* 读一组原始值。通信失败返回 false（*out 被清零）。 */
bool bsp_imu_read(bsp_imu_raw_t* out);

/* 读 0x00/0x01 两个字节原样返回。**不判定身份**，理由见文件头。 */
bool bsp_imu_chip_ids(uint8_t* id0, uint8_t* id1);

/* 采样 n 次取平均后的加速度模长，单位 mg（1000 = 1g）。
 * 静止放置时应接近 1000 —— 这是本模块唯一的机器判据。
 * 未就绪或通信失败返回 0。 */
uint32_t bsp_imu_accel_mg(uint8_t samples = 16);
