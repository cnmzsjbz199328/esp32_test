#pragma once
#include <Arduino.h>

typedef struct {
    int16_t ax, ay, az;
    int16_t gx, gy, gz;
    int16_t temp;
} bsp_imu_raw_t;

bool bsp_imu_init(void);
bool bsp_imu_ready(void);
bool bsp_imu_read(bsp_imu_raw_t* out);
bool bsp_imu_chip_ids(uint8_t* id0, uint8_t* id1);
uint32_t bsp_imu_accel_mg(uint8_t samples = 16);
