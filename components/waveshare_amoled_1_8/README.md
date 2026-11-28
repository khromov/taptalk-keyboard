# Board support for the Waveshare ESP32-S3-Touch-AMOLED-1.8, V1 and V2

This is [waveshare/esp32_s3_touch_amoled_1_8](https://components.espressif.com/components/waveshare/esp32_s3_touch_amoled_1_8)
2.0.3, Apache-2.0 (see [LICENSE](LICENSE)), changed so that one firmware image
runs on both board revisions.

Waveshare sells two incompatible boards under one name, and its BSP has a
major version for each. 1.x drives the V1 panel (SH8601) and 2.x the V2 panel
(CO5300), and neither drives the other's. Both boards share every pin, so this
copy tells them apart at runtime by their touch controller and gives each
panel the driver and init sequence its own BSP line uses:

| | Panel | Touch (I2C) | Bring-up |
|---|---|---|---|
| V1 | SH8601 | FT3168 at `0x38` | as BSP 1.1.4, verbatim |
| V2 | CO5300 | CST816S at `0x15` | as BSP 2.0.3, verbatim |

The changes, all in `esp32_s3_touch_amoled_1_8.c`:

- `bsp_board_revision()` (new, declared in `bsp/esp32_s3_touch_amoled_1_8.h`)
  probes the touch controller and caches the answer.
- `bsp_display_new()` calls `display_new_sh8601()` on V1, and on V2 the
  unchanged 2.0.3 code, now `display_new_co5300()`.
- The V1 init sequence and the `esp_lcd_sh8601` dependency come from 1.1.4.

Everything else is 2.0.3 as published. TapTalk powers the panel and releases
the touch reset through the IO expander before any of this runs (`main/app_main.c`,
`panel_power_up()`). That way the touch controller answers by the time it is
probed, and a warm reset starts the panel from off, as a cold boot does.
