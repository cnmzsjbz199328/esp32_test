#pragma once

#include <Arduino.h>

namespace ecp {
namespace cardputer {

struct ImuSample {
    uint32_t seq;
    int16_t ax, ay, az; // milli-g
    int16_t gx, gy, gz; // dps
};

class ImuPublisher {
public:
    ImuPublisher() = default;

    void begin();
    void calibrate_neutral();
    bool poll(uint32_t now_ms, ImuSample& out_sample);

private:
    uint32_t m_seq{0};
    uint32_t m_last_sample_ms{0};
    float m_off_ax{0}, m_off_ay{0}, m_off_az{0};
};

}  // namespace cardputer
}  // namespace ecp
