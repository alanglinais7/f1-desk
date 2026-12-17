# F1 Desk Display

Firmware for a Waveshare ESP32-S3-Touch-LCD-7 (800x480) desk display, built as a gift for a
Max Verstappen fan. Max is highlighted on every page.

| Page | Shows |
| --- | --- |
| NEXT | Countdown to the next session, the weekend schedule in local time, Max's season card |
| LIVE | Live timing during sessions: order, gaps, intervals, tyres, pit stops, flags, race control |
| MAP | The circuit with every car placed on track |
| DRIVERS / TEAMS | Championship standings |
| LAST RACE | Full result of the latest race |
| REPLAYS | Max's five 2026 wins, replayed lap by lap through LIVE and MAP (1x, 4x, 16x, last 5 laps) |

- **Setup** (gear icon, and automatically at first boot): WiFi network and password with an
  on-screen keyboard, time zone, 12/24-hour clock, screen off at night, update check, reset.
- **Off-season:** when the new season has no races yet, the countdown uses known key dates
  (pre-season testing, the opener), and standings fall back to the last finished season.
  The last good data is cached, so the screens fill instantly at boot.
- **Replays** run whenever no live session is on (Abu Dhabi loops by default); a live session
  takes over automatically and the replay resumes 10 minutes after it ends.
- **Updates** come from this repository's GitHub releases: the display checks once a day
  and installs anything newer. A new version that crashes at boot is rolled back automatically.

## Releasing an update

1. Bump `FW_VERSION` in `f1desk/AppConfig.h` and commit.
2. `tools/release.sh 1.0.1 "What changed"` builds without the development WiFi (and checks the
   binary doesn't contain it), then creates the GitHub release with `f1desk.bin` and `version.txt`.

## Data sources

| Data | Source |
| --- | --- |
| Standings, calendar, last race | Jolpica (`api.jolpi.ca`) |
| Live timing, tyres, flags | `livetiming.formula1.com` (SignalR, no login; car positions are estimated) |
| Replays and their track outlines | OpenF1 history (`api.openf1.org`, free tier) |
| Circuit outlines for live sessions | MultiViewer (`api.multiviewer.app`) |

## Origins

- `f1desk/` starts from [f1-football-dashboard-esp32-p4](https://github.com/snckwf/f1-football-dashboard-esp32-p4)
  at commit 7ef969e (MIT, Massimiliano Sandrin). See `licenses/`.
- `reference/af1-pit-wall/` holds the OpenF1 replay code from
  [af1-pit-wall](https://github.com/LoganShmogan/af1-pit-wall) at commit dee1009 (MIT, AF1 contributors);
  `f1desk/Replay.cpp` follows its download, gzip and parsing approach.
- `f1desk/esp_panel_board_custom_conf.h` is adapted from ESP32_Display_Panel's board profile (Apache-2.0, Espressif).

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
- **LVGL draws directly into the frame buffers** (saves 64 KB of internal RAM for TLS). Still change
  objects only when something really changed (`uiVisibile`, `uiSetBg`, `uiSetFont`, `uiSetText`):
  moving an object to the foreground redraws its whole parent.
- **Internal RAM is the limit:** this core's TLS (mbedTLS) can only allocate internal RAM. With WiFi up
  and two TLS connections open, about 38 KB stays free. Keep big buffers in PSRAM and stacks small.
- **Don't use `HTTPClient::writeToStream` on core 0:** on a slow TLS link it spins without yielding and
  trips the idle-task watchdog. `httpGet()` in `Net.cpp` waits politely (and can ask for gzip).
- **The ROM gzip decompressor's state is ~11 KB:** allocate it in PSRAM (`Replay.cpp`), not on a task stack.
- **LVGL double buffering:** two frame buffers in PSRAM, swapped at the end of a frame, so redraws never show.

