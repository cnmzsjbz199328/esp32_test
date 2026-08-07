#pragma once
#include <Arduino.h>

/* 姿态链路：0x6B 上的 QMI8658C 六轴（三轴加速度 + 三轴陀螺）。
 * v0.16.0 起「称其为」变成「是」—— WHO_AM_I 对上了手册期望值，见下。
 *
 * ⚠️ 硬约束：与 CST816 / ES8311 / ES7210 共用 IO42/IO41 这条 I2C 总线
 * （bsp_pins.h 的 BSP_PIN_I2C_SDA/SCL）。本模块自己调 Wire.begin()，幂等，
 * 与 audio.cpp / test_i2c() 谁先谁后都不影响。
 *
 * v0.16.0：**手册入档，身份判定成立。** QMI8658C Datasheet Table 23 印着
 * `WHO_AM_I 0x05 - to identify the device is a QST sensor`，实机读 0x00 = 0x05。
 * 与 ES8311 走的是完全同一条路：v0.11.0 拿到手册才有期望值，v0.12.0 才对上。
 *
 * ⚠️ **只判 0x00，不判 0x01。** REVISION_ID 的手册自相矛盾 —— Table 20 的默认值列
 * 写 01101000(=0x68)，Table 23 同一个寄存器写 0x79，而实机读到 0x7C。三个数。
 * 拿它去判 PASS/FAIL 会让一块完全正常的板子报 FAIL。`bsp_imu_chip_ids()` 仍把
 * 两个字节都交出来，但第二个只供打印与排障。详见 docs/SOURCES.md §4.12。
 *
 * 本模块另有一条**不依赖手册**的判据：**重力。** 静止时三轴加速度的模长必须是 1g，
 * 它同时校验寄存器映射、量程换算与器件是否真在工作，且不可能靠巧合蒙对。
 * v0.15.0 全靠它；v0.16.0 手册来了也不撤 —— 身份对了不等于链路通，
 * 两条判据管的是不同的失效模式（见 SOURCES.md §4.11）。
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
