# ESP32-S3-Touch-AMOLED-2.06 SD_MMC notes

Source: official Waveshare demo repo `examples/arduino/07_LVGL_SD_Test/07_LVGL_SD_Test.ino`, read on 2026-08-11.

Relevant facts used by this BSP:

- Includes Arduino `SD_MMC.h`.
- Calls `SD_MMC.setPins(SDMMC_CLK, SDMMC_CMD, SDMMC_DATA)`.
- Calls `SD_MMC.begin("/sdcard", true)`, so the card is mounted in 1-bit SDMMC mode.
- Checks `SD_MMC.cardType()` against `CARD_NONE`.
- Reports card type and `SD_MMC.cardSize()`.

The official `pin_config.h` also defines `SDMMC_CS = 17`, but the official SD_MMC mount path does not pass CS to `SD_MMC.setPins()` or `SD_MMC.begin()`. The BSP therefore treats the usable data path as CLK/CMD/D0 1-bit SDMMC, not SPI.
