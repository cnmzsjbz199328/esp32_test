#include "imu_publisher.h"

#include <M5Cardputer.h>

namespace ecp {
namespace cardputer {

constexpr uint32_t SAMPLE_INTERVAL_MS = 100; // 10 Hz rate limit
constexpr int DEADZONE_MG = 30;               // 死区阈值 milli-g

void ImuPublisher::begin()
{
    m_seq = 0;
    m_last_sample_ms = 0;
    calibrate_neutral();
}

void ImuPublisher::calibrate_neutral()
{
    float ax = 0, ay = 0, az = 0;
    int samples = 0;
    for (int i = 0; i < 10; ++i) {
        if (M5.Imu.update()) {
            auto data = M5.Imu.getImuData();
            ax += data.accel.x * 1000.0f;
            ay += data.accel.y * 1000.0f;
            az += (data.accel.z - 1.0f) * 1000.0f; // Offset 1g gravity from Z
            samples++;
        }
        delay(10);
    }
    if (samples > 0) {
        m_off_ax = ax / samples;
        m_off_ay = ay / samples;
        m_off_az = az / samples;
    }
}

bool ImuPublisher::poll(uint32_t now_ms, ImuSample& out_sample)
{
    if (now_ms - m_last_sample_ms < SAMPLE_INTERVAL_MS) {
        return false;
    }

    if (!M5.Imu.update()) {
        return false;
    }

    auto data = M5.Imu.getImuData();
    float raw_ax = data.accel.x * 1000.0f - m_off_ax;
    float raw_ay = data.accel.y * 1000.0f - m_off_ay;
    float raw_az = data.accel.z * 1000.0f - m_off_az;

    // Deadzone clamping
    if (abs(raw_ax) < DEADZONE_MG) raw_ax = 0;
    if (abs(raw_ay) < DEADZONE_MG) raw_ay = 0;
    if (abs(raw_az) < DEADZONE_MG) raw_az = 0;

    m_last_sample_ms = now_ms;
    out_sample.seq = ++m_seq;
    out_sample.ax = static_cast<int16_t>(raw_ax);
    out_sample.ay = static_cast<int16_t>(raw_ay);
    out_sample.az = static_cast<int16_t>(raw_az);
    out_sample.gx = static_cast<int16_t>(data.gyro.x);
    out_sample.gy = static_cast<int16_t>(data.gyro.y);
    out_sample.gz = static_cast<int16_t>(data.gyro.z);

    return true;
}

}  // namespace cardputer
}  // namespace ecp
