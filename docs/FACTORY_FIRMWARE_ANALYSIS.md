# ESP32-S3-ePaper-1.54 factory firmware analysis

Analysis target: `backup_epaper154_factory_20260807.bin`

SHA256: `E2BC675517B9C0F498BABB8B59E5ABC45994140088A059F0EEC515E2DD02BEDB`

Date: 2026-08-07

## Summary

The factory firmware backup confirms the same I2C pins already used by this BSP:

```text
Board: S3_ePaper_1_54
i2c: {sda: 47, scl: 48}
```

So the v0.5.0 all-miss I2C result is currently not explained by a simple SDA/SCL swap or by copied pins from the wrong board profile.

The firmware also contains runtime paths for the expected I2C peripherals:

```text
./components/i2c_bsp/i2c_bsp.c
i2c_new_master_bus(&i2c_bus_config, &user_i2c_handle)
i2c_master_bus_add_device(user_i2c_handle, &dev_cfg, &rtc_dev_handle)
i2c_master_bus_add_device(user_i2c_handle, &dev_cfg, &shtc3_handle)
PCF85063
shtc3
./components/touch_bsp/touch_bsp.cpp
touch_bsp::touch_bsp(int, int, int, int)
```

This makes the current failure more likely to be one of:

- board revision / assembly difference from the published schematic and demo package
- I2C bus power or pull-up domain not enabled by the current smoke firmware
- physical bus stuck low/high, missing pull-ups, or solder/connector issue
- runtime initialization hidden in non-printable code paths rather than visible config strings

## Flash Layout

Standard offsets are present:

| Offset | Purpose | Notes |
|---:|---|---|
| `0x000000` | bootloader image | ESP image magic `0xE9` |
| `0x008000` | partition table | valid entries below |
| `0x010000` | factory app image | ESP image magic `0xE9` |

Partition table:

| Label | Type | Subtype | Offset | Size |
|---|---:|---:|---:|---:|
| `nvs` | `0x01` | `0x02` | `0x009000` | `0x006000` |
| `phy_init` | `0x01` | `0x01` | `0x00F000` | `0x001000` |
| `factory` | `0x00` | `0x00` | `0x010000` | `0x3F0000` |

The dump is an 8 MB flash image with a single factory app partition.

## App Identity

The app descriptor area contains:

```text
project_name: 02_ePaper_1_54_Test
time: 19:23:28
date: Jan  4 2026
idf: v5.4.3
```

This looks like a factory/demo test app, not a minimal bootloader-only or OTA image.

## Board Config Table

The board config table contains multiple Espressif/Waveshare board profiles. The relevant ePaper profile is:

```text
Board: S3_ePaper_1_54
i2c: {sda: 47, scl: 48}
i2s: {bclk: 15, ws: 38, dout: 45, din: 16, mclk: 14}
in_out: {codec: ES8311, pa: 46, use_mclk: 1, pa_gain:6}
```

Direct match with current BSP:

| Signal | Current BSP | Factory firmware string | Result |
|---|---:|---:|---|
| I2C SDA | `47` | `47` | match |
| I2C SCL | `48` | `48` | match |
| I2S BCLK/SCLK | `15` | `15` | match |
| I2S LRCK/WS | `38` | `38` | match |
| I2S DOUT/ASDOUT | `16` | `16` | match |
| I2S DIN/DSDIN | `45` | `45` | match |
| I2S MCLK | `14` | `14` | match |
| PA control | `46` | `46` | match |

No `sdcard` block appears under `S3_ePaper_1_54` in this board config table, even though the firmware includes generic SD card code. No EPD pin table is visible in this config block either; EPD pins are likely passed to or hardcoded inside `epaper_driver_bsp`.

## Useful Positive Evidence

The firmware contains these ePaper display symbols:

```text
./components/epaper_driver_bsp/epaper_driver_bsp.cpp
epaper_driver_display::epaper_driver_display(int, int, custom_lcd_spi_t)
void epaper_driver_display::spi_gpio_init()
void epaper_driver_display::spi_port_init()
void epaper_driver_display::EPD_DisplayPartBaseImage()
void epaper_driver_display::EPD_DisplayPart()
```

It also contains the expected board/test task names:

```text
S3_ePaper_1_54
button_power_task
power_Testing_task
touch_test_task
```

These strings support that the backup is the correct board's factory/demo firmware.

## Useful Negative Evidence

The following strings were not found:

```text
BoardPower
VBAT
EPD_ON
Audio_ON
BAT_Control
EPD3V3
EPD_PWR
```

Absence of these strings does not prove the functions are absent; they may have been optimized, named differently, or represented only by GPIO numbers in compiled code. It does mean the power sequence cannot be reconstructed from readable strings alone.

## Working Interpretation

v0.5.0 already tested:

- expected addresses `0x38`, `0x51`, `0x70`
- `VBAT off + 100kHz`
- `VBAT on + 100kHz`
- `VBAT on + 400kHz`
- official FT6336 reset timing

The factory firmware now adds one important fact: it also names I2C as `SDA=47, SCL=48`.

Therefore the next best investigation is not another software frequency/reset tweak. The next useful tests are electrical or differential:

1. Probe GPIO47 and GPIO48 idle levels before and after `Wire.begin()` / IDF I2C init.
2. Check whether either line is stuck low.
3. Measure whether the I2C pull-up rail exists with each rail enable at its active level (`EPD_PWR_EN=6` is active-low).
4. Temporarily add a bus-unwedge sequence: release I2C peripheral, configure SCL/SDA open-drain with pull-ups, clock SCL 9 to 16 times, then retry expected addresses.
5. If logic analyzer access is available, capture the factory firmware's I2C startup and compare against this BSP.

Do not upgrade any ePaper I2C pin from `[REF]` to `[OK]` from this analysis. The factory firmware is a strong independent reference, but it is still not a successful electrical ACK on the user's board.

## Update 2026-08-08 — Firmware Re-Flashed and Run

The static analysis above stopped short of the most valuable use of this backup: **running it**. That was done on 2026-08-08.

Full 8MB image written at `0x0`, hash verified, MAC confirmed `ac:27:6e:d1:e8:bc` (same board). Boot log captured to `baseline/factory_epaper_154_boot.log`.

### Result

The factory firmware **lit the ePaper display** (confirmed visually by the user). This single observation eliminated the entire "board or panel is defective" branch, which four rounds of BSP-side probing (v0.5.0 → v0.6.1) could not have resolved.

The boot log also delivered evidence the string dump could not:

```text
I (997)  gpio: GPIO[6] | InputEn: 0| OutputEn: 1| ...
I (1005) gpio: GPIO[17]| InputEn: 0| OutputEn: 1| ...
I (1014) gpio: GPIO[42]| InputEn: 0| OutputEn: 1| ...
I (3254) shtc3: ID:0887
Name: SD   Type: SDHC   Size: 29818MB   SSR: bus_width=1
```

- All three DEV POWER pins (`6` / `17` / `42`) are configured as outputs before any peripheral runs. The BSP was driving only `6` and `17`; `42` was left floating.
- `shtc3: ID:0887` is a live I2C ACK on this board — the bus itself is electrically sound.
- The SD card enumerates at 29818MB SDHC over 1-bit SDMMC, confirming `BSP_PIN_SD_CLK/CMD/D0` = `39/41/40` and `BSP_SD_BUS_WIDTH = 1` work on real hardware. Note `bsp_caps.h` still declares `BSP_HAS_SDCARD 0`; the BSP has no SD implementation, so this remains evidence, not a capability.

### Correction to the "Working Interpretation" above

That section recommended electrical/differential measurement as the next step. That was the wrong ranking. The cheapest and most decisive next step was to **run the reference implementation**, which required no instruments, no new code, and one flash cycle. Item 5 of that list ("compare against factory firmware") should have been item 1.

### What this did *not* settle

Driving IO42 turned out **not** to be the fix. The v0.6.2 power-domain probe (1500ms dwell, single-variable isolation, two repetitions) found the I2C rail UP in all 8 level combinations of IO6/IO17/IO42, including all three low. So none of them gates the I2C pull-up domain, and the v0.6.1 → v0.6.2 change from bus-low to four-device ACK remains **unattributed** — running the factory firmware is still a candidate cause via residual latched state.

Cold-boot attribution could not be completed: a long-press of PWR did not cut battery power, and repeatedly driving IO17 low from firmware did not either (which does establish that **IO17 is not the battery latch cutoff**). An `RTC_NOINIT_ATTR` magic-word detector now ships in `ui.cpp` and prints `BOOT COLD-power-was-lost` / `WARM-power-never-lost` on every boot, so the attribution will resolve itself the first time the board genuinely loses power.

EPD remains unresolved and is now known to be **independent of the power domain**: in the same v0.6.2 run where all four I2C devices answered, the three-stage full refresh completed with BUSY returning at 1755ms and the panel still showed the factory image.
