# FT3168 / Arduino_FT3x68 Notes

Source checked on 2026-08-11 from official repository:
`waveshareteam/ESP32-S3-Touch-AMOLED-2.06`, commit `434e5bfa90178d56a3f9f939b76b5f9ef787a7dd`.

Relevant files:

- `examples/arduino/libraries/Arduino_DriveBus/src/touch_chip/Arduino_FT3x68.h`
- `examples/arduino/libraries/Arduino_DriveBus/src/touch_chip/Arduino_FT3x68.cpp`
- `examples/arduino/03_LVGL_PCF85063_simpleTime/03_LVGL_PCF85063_simpleTime.ino`

Facts used by this BSP:

- Arduino examples instantiate `Arduino_FT3x68` as `FT3168` on `FT3168_DEVICE_ADDRESS`.
- `FT3168_DEVICE_ADDRESS` is `0x38`.
- `FT3x68_RD_DEVICE_ID` is register `0xA0`; the source comment maps `FT3168` to device id `0x03`.
- Coordinate path reads `FingerNum@0x02`, `X1posH/L@0x03/0x04`, `Y1posH/L@0x05/0x06`.
- Power mode register is `0xA5`; official init writes monitor mode `0x01`.
- Official reset sequence is high 1 ms, low 20 ms, high 50 ms.

Boundary:

- The checked FT3168 datasheet backs I2C speed, not the I2C address or register map.
- The register map above is therefore `[REF]` from official Arduino example/library source, not datasheet-backed `[OK]`.
