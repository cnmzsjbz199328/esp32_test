# ESP32-S3-Touch-AMOLED-2.06 ES8311 audio notes

Source: official Waveshare demo repo `examples/arduino/08_ES8311/08_ES8311.ino`, read on 2026-08-11.

Relevant facts used by this BSP:

- Uses `ESP_I2S.h` / I2S standard mode.
- Creates ES8311 at address `ES8311_ADDRRES_0`, which is `0x18` in the bundled ES8311 driver header.
- Configures ES8311 with 16-bit input/output resolution.
- Uses sample rate `EXAMPLE_SAMPLE_RATE = 16000`.
- Calls `i2s.begin(I2S_MODE_STD, EXAMPLE_SAMPLE_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO, I2S_STD_SLOT_BOTH)`.

The BSP uses the project-local ES8311 driver and ESP-IDF I2S API so the same I2S controller can also receive ES7210 microphone samples through the shared MCLK/SCLK/LRCK signals.
