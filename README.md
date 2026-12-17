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
- Wi-Fi for development: copy `f1desk/secrets.example.h` to `f1desk/secrets.h` (git-ignored).

```
arduino-cli compile --fqbn esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default f1desk
arduino-cli upload -p /dev/cu.usbmodem<...> --fqbn <same> f1desk
```

## Hardware notes (learned on the real board)

- **UART switch:** the board has a UART1/UART2 selector. It must be on **UART1**, or the UART USB-C
  port isn't connected to the chip (no upload, no serial log). It shipped on UART2.
- **Pixel clock 12 MHz** (library profile says 16): at 16 MHz the left edge flickered because the
  RGB bounce buffers couldn't be refilled from PSRAM fast enough. Set in `f1desk/esp_panel_board_custom_conf.h`.
- **LVGL draws directly into the visible frame buffer** (saves 64 KB of internal RAM for TLS), so any
  redraw can be seen. Change objects only when something really changed (`uiVisibile`, `uiSetBg`,
  `uiSetFont`, `uiSetText`); moving an object to the foreground redraws its whole parent.
- **Internal RAM is the limit:** this core's TLS (mbedTLS) can only allocate internal RAM. With WiFi up
  and two TLS connections open, about 49 KB stays free. Keep big buffers in PSRAM and stacks small.

