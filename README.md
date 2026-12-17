# F1 Desk Display

Firmware for a Waveshare ESP32-S3-Touch-LCD-7 (800x480) desk display: F1 standings,
countdown, replays of Max's 2026 wins and live timing. See `F1-Desk-Display-Plan.md`.

## Origins

- `f1desk/` starts from [f1-football-dashboard-esp32-p4](https://github.com/snckwf/f1-football-dashboard-esp32-p4)
  at commit 7ef969e (MIT, Massimiliano Sandrin). See `licenses/`.
- `reference/af1-pit-wall/` holds the OpenF1 replay code from
  [af1-pit-wall](https://github.com/LoganShmogan/af1-pit-wall) at commit dee1009 (MIT, AF1 contributors),
  used as the base for the replay source.

## Build

- ESP32 Arduino core 3.3.12
- Libraries: ESP32_Display_Panel 1.0.4, ESP32_IO_Expander 1.1.1, esp-lib-utils 0.2.3, lvgl 9.4.0, ArduinoJson 7.4.3
- Board: ESP32S3 Dev Module, PSRAM OPI, Flash 16MB, partition "16M Flash (3MB APP/9.9MB FATFS)",
  USB CDC On Boot disabled; upload through the USB-C port marked UART.
