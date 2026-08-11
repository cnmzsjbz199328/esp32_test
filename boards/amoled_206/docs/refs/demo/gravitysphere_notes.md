# Waveshare GravitySphere / Immersive block notes

Source: official Waveshare demo repo `waveshareteam/ESP32-S3-Touch-AMOLED-2.06`,
`examples/esp-idf/04_Immersive_block/main/main.c`, read on 2026-08-11.

Relevant implementation facts:

- The demo is ESP-IDF based and depends on `waveshare/esp32_s3_touch_amoled_2_06`,
  `waveshare/qmi8658`, and `lvgl/lvgl`.
- Display startup is delegated to the board BSP through `bsp_display_start()`.
- Moving shapes are LVGL objects created with `lv_obj_create(lv_screen_active())`.
- Circle-like shapes are made by sizing an object to `2 * radius` and setting
  `LV_RADIUS_CIRCLE`.
- QMI8658 accelerometer data is sampled in a FreeRTOS task. The example uses a
  20 ms task delay for the motion update loop.
- Before moving objects, the task takes the display/LVGL lock with
  `bsp_display_lock()`, updates each shape with `lv_obj_set_pos()`, then calls
  `bsp_display_unlock()`.
- Therefore old-area erase, new-area redraw, dirty-region handling, and panel
  flush scheduling are owned by LVGL plus the Waveshare BSP display port, not by
  application-level manual `draw/fill/erase` calls.

Use in this BSP:

- The `amoled_206` Arduino firmware does not currently use the official ESP-IDF
  BSP/LVGL display stack.
- `interactive_test.cpp` can only approximate the official model by keeping an
  object state, invalidating old/new bounding boxes, compositing a dirty rect,
  waiting for TE, and sending one QSPI bitmap burst.
- The WATER LEVEL bubble artefact is frozen in v0.15.1. Future work should move
  this problem into the display driver/LVGL stack instead of repeatedly changing
  the bubble artwork at application level.
