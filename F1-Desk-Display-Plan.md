# F1 Desk Display: Gift Plan (revised)

A small touchscreen that sits on a desk and shows F1 standings, the next race countdown, replays of Max's 2026 wins and, during sessions, live timing. Built for a Max Verstappen fan, with Max highlighted throughout.

**Deadline:** December 24, 2026
**Revised:** December 14, 2026, after reading both codebases and testing the data sources that day. Prices and stock were checked the same day.

We own the software and can change anything in it. The only things we can't change are the hardware we can get in time and the calendar.

## Status: December 16, 2026

**Software is done** and running on the board as v1.0.2, the same version as the latest
[GitHub release](https://github.com/alanglinais7/f1-desk/releases). Code: [alanglinais7/f1-desk](https://github.com/alanglinais7/f1-desk).

**Board bought:** Waveshare **ESP32-S3-Touch-LCD-7** (7", 800x480, Amazon, $49.91), not the 4.3"
or the P4 7B. It needs the same software port as the 4.3 but has a bigger screen. Its UART switch must stay on **UART1**.

### Done

- [x] Ported to the board: display, touch, backlight, Wi-Fi, memory tuning, no flicker
- [x] NEXT: countdown to the next session, schedule in local time, Max's season card
- [x] Off-season fallbacks: testing (Feb 24-27) and Bahrain (Mar 12-14) dates, last season's standings, data cached
- [x] Max highlighted on every list and on the map
- [x] REPLAYS: Max's five 2026 wins played through LIVE and MAP (1x/4x/16x, last 5 laps); Abu Dhabi loops by default
- [x] On-screen setup: Wi-Fi with keyboard, time zone, 12/24-hour clock, night mode, update check, reset
- [x] Updates from GitHub releases with automatic rollback; `tools/release.sh` publishes them (cached build)
- [x] Football and audio removed

### Left

- [ ] **Case:** the Printables case in this plan is for the 4.3" and won't fit. Find one for the
      ESP32-S3-Touch-LCD-7 (search Printables and MakerWorld) and get it printed by Dec 23, or use a stand/frame
- [ ] **Watch the next over-the-air update:** the fix for the first attempt's watchdog restart was flashed by USB, not yet tested over the air
- [ ] **Check night mode:** screen off 11 PM to 7 AM, any tap wakes it for a minute
- [ ] **Leave it running for several hours** (replay looping) and check for crashes
- [ ] **Dec 24, before wrapping:** Setup > Reset, so it forgets this Wi-Fi and starts on the setup screen for him
- [ ] Optional: LEGO RB20, USB-C data cable and a 5V/2A adapter in the box
- [ ] **Feb 24-27:** first real live-timing test during pre-season testing; fix by GitHub release if needed

The plan below is the one from December 14, kept for reference. Some of it was overtaken by the board choice above.

## What he gets on Christmas

- Countdown to pre-season testing (February 24-27, Bahrain), then to the Bahrain GP (March 12-14)
- Final 2026 driver and constructor standings
- A menu of Max's five 2026 wins to replay, starting with the Abu Dhabi season finale
- Live timing, built in but idle until testing starts

No F1 is running over Christmas, so nothing live will happen until testing. Both 2027 dates could move because of the situation in the Middle East. In 2026 the Bahrain GP was held in Malaysia.

## What was checked on December 14

| Claim | Result |
|---|---|
| F1's free live feed works without a login | Yes. Connected, and every topic the code uses came back. Car positions and car telemetry are still missing, as expected. |
| OpenF1 has 2026 race data for replays | Yes, including car positions on track (tested on Las Vegas) |
| Max's 2026 wins | Bahrain (held in Malaysia), Singapore, Mexico City, Las Vegas, Abu Dhabi. He finished 2nd in the championship, behind Antonelli. |
| Max's car number | **3** in 2026 (not 1 or 33) |
| Board flash size | 16MB. The module is the ESP32-S3-WROOM-1-N16R8, with 8MB PSRAM. |
| Display library supports the 4.3 | Yes, as `BOARD_WAVESHARE_ESP32_S3_TOUCH_LCD_4_3` |
| 2027 dates | Testing February 24-27 and Bahrain GP March 12-14 (several sources agree) |
| Countdown data over Christmas | **Missing.** Jolpica's "next race" already points at 2027, which has no races listed yet. |

## Decide on Tuesday morning, December 15: which board

The software was written and tested on the **Waveshare ESP32-P4-WIFI6-Touch-LCD-7B** (7", 1024×600, speaker included). On that board we can skip the display driver rewrite and the layout resize, which is about half the schedule. It also has much more memory headroom, keeps the sound alerts, and the repo already includes STL files for its case and stand.

The catch is shipping. Waveshare ships from China, which means about December 21-30. That's too late. Amazon US has listings (for example B0FSXGK4TG), but I couldn't check their delivery dates.

**Before 9am PT:**

1. Check Amazon for the **7B**. It must be the 1024×600 7B. The "-C" version adds a camera and is also fine. Don't buy the plain "7 inch" P4 board, which is 720×1280 and won't run this layout.
2. If it can arrive by **December 19**, follow **Path A**. Otherwise follow **Path B**.
3. Order the PiShop S3 board either way. On Path A it costs $33 and serves as insurance.

## Order on Tuesday, December 15

### Board

**Both paths:** buy the [Waveshare ESP32-S3-Touch-LCD-4.3 at PiShop](https://www.pishop.us/product/esp32-s3-4-3inch-display-development-board/), $32.99, Waveshare SKU 25948. It was in stock on December 14.

- The same-day shipping cutoff is noon Eastern.
- Choose FedEx 2Day (2-3 business days, not guaranteed; no overnight option). Expect it around December 17-19.
- Make sure it is the 4.3, not the 4.3B or 4.3C. Those are different boards.

**Path A only:** also buy the 7B on Amazon. Expected price is about $47-58, based on Waveshare's own price; the Amazon price wasn't checked.

### Case

**Path A:** the repo's `case_3d` folder has four parts: bezel, body, stand and speaker cap. Print all four in PLA. The models are CC BY-SA. The repo doesn't give a screw size, so buy small screws locally after a test fit.

**Path B:** use `Case.stl` from [this Printables model](https://www.printables.com/model/1690244-esp32-s3-43-lcd-case). Printables blocked my check, so first confirm on the page that it says **4.3**, not 4.3B. `Base_mini` is an optional battery extender and isn't needed. As a fallback, there is a [MakerWorld frame and stand for the 4.3](https://makerworld.com/en/models/374370).

**Ordering (either path):**

1. Upload the STL files to [Get3DPrints](https://www.get3dprints.com/quote) (Ogden, Utah). Choose PLA, and ask for navy or black.
2. Check the estimated delivery date. Order only if it is December 22 or earlier, and pay for faster shipping if that's what it takes.
3. Pay the emailed link right away, since that confirms the order.

**Backup:** [Print&Ship](https://www.printandship.us/) (Houston) prints in 1-2 days, but USPS Express adds 4-5 days. Email orders@printandship.us and ask for a 24-48 hour rush. A local library or makerspace may be able to print it the same day.

### LEGO car (optional)

LEGO Speed Champions Red Bull RB20, set 77243, about $20-27. Last seen at Best Buy for $19.99.

### Also needed

- USB-C data cable (not charge-only)
- 5V USB-C power adapter, at least 2A

## Budget

| Item | Path A | Path B |
|---|---|---|
| 7B board | About $47-58 (not quoted) | n/a |
| S3 board | $32.99 (backup) | $32.99 |
| Shipping, case print, case shipping | About $35-60 (four larger parts, not quoted) | About $27-47 (not quoted) |
| **Display total** | **About $115-150** | **About $60-80** |
| LEGO car | $20-27 | $20-27 |

## Software

### Starting points

| Project | What we take from it | License |
|---|---|---|
| [f1-football-dashboard-esp32-p4](https://github.com/snckwf/f1-football-dashboard-esp32-p4) | Main codebase: live timing, standings, calendar, track map, interface, PSRAM memory helpers | MIT (code), CC BY-SA (case and images) |
| [af1-pit-wall](https://github.com/LoganShmogan/af1-pit-wall) | Only the OpenF1 replay data code (`AF1/src/F1Data.cpp`) and its gzip download trick | MIT |

af1-pit-wall draws with a different graphics library (Arduino_GFX, not LVGL) and stores race data in its own format. Its screens can't be reused, but its data loading can. Keep both license notices in the repo.

### Where the data comes from

| Data | Source | Cost |
|---|---|---|
| Standings, calendar, last race | Jolpica | Free |
| Race replay, including car positions | OpenF1 history | Free, about 30 requests a minute |
| Live timing, tyres, flags | F1's own timing feed (`livetiming.formula1.com/signalrcore`) | Free, no login, unofficial |
| Track outlines | MultiViewer | Free |

During live sessions, exact car positions aren't in F1's free feed, so the code estimates them from lap times. Replays have real positions from OpenF1.

### Software design

These changes apply to both boards. Most of them can be built before a board arrives.

1. **Replays run through the live screen.** Write a replay source that fills the same live-timing data (`F1Live` in `DataModel.h`) that F1's feed fills. The live timing screen then shows the replay, so it gets tested properly before Christmas instead of in February. Feed it OpenF1 car positions so the replay map shows exact positions.
2. **A replay menu for Max's wins.** Each race is just an OpenF1 session ID, so offering all five costs little more than offering one. Abu Dhabi is the default.
3. **Fallbacks for the off-season:**
   - When Jolpica has no next race, count down to hard-coded key dates: testing February 24, then Bahrain March 12.
   - When "current" standings come back empty, which is likely once Jolpica switches to 2027, load the previous season's.
   - Save the last good data to flash, so the screen isn't blank if it boots without internet.
4. **Setup screen on the device:**
   - Scan for Wi-Fi networks, pick one, type the password on an on-screen keyboard, and pick a time zone.
   - Save the settings in flash.
   - Make it reachable again later through a settings button.
   - Remove the hard-coded network, Italian time zone and Italian time server.
   - The boards only support 2.4GHz Wi-Fi.
5. **Updates pulled from GitHub.** Push-style updates only work on your own network, so they won't reach his house. Instead, the device checks a GitHub Release once a day, and from a button, and installs anything newer. Show the version number on screen.
6. **Highlight Max by his code "VER", not by car number.**
7. **One network request at a time.** Run a single network task, or put a lock around downloads, and stay under OpenF1's rate limit. This matters most on the S3.
8. **Remove the football features:** `FootballClient.cpp`, `UiFootball.cpp`, the football tab and the football task.
9. **Night mode:** turn the screen off overnight. The S3 board can only switch the backlight on or off, so it can't dim.

### S3-specific work (Path B only)

| Area | Original (7B) | S3 4.3 |
|---|---|---|
| Chip | ESP32-P4, 768KB internal RAM, 32MB PSRAM | ESP32-S3, 512KB internal RAM, 8MB PSRAM |
| Screen | 1024×600, mounted upside down | 800×480, no rotation |
| Display driver | EK79007 over MIPI-DSI | ST7262 over RGB |
| Touch | GT911 | GT911 (reset through the CH422G expander) |
| Backlight | Dimmable | On/off through the CH422G chip |
| Audio | Built-in speaker | None, so remove `Audio.cpp` and the sound calls |

1. **Rewrite `BoardLvgl.cpp` on top of the library's 4.3 board profile.** The profile already sets up the bounce buffer, the CH422G backlight and the touch reset. Delete the 180° rotation code.
2. **Change how the screen redraws.** The code currently redraws the whole screen on every change, which the P4 can afford and the S3 can't. Switch LVGL to partial redraws, or to direct mode with the panel's two frame buffers.
3. **Rework the layout for 800×480.** The geometry is hard-coded for 1024×600, in `Ui.h` and about 50 positions in `UiF1.cpp`. Removing the football tab frees space for a replay tab. Remove the font sizes that end up unused.
4. **Watch for screen drift.** Wi-Fi traffic can make an RGB screen on the S3 drift or shift. Test while a replay is downloading. If it drifts, try a bigger bounce buffer or a lower pixel clock.
5. **Watch internal RAM.** The 512KB live-feed buffer already sits in PSRAM, where 8MB is plenty, so shrinking it won't help. The real limit is internal RAM: Wi-Fi, task stacks and secure connections all draw from it. On the P4 the original author got down to 59KB free before moving screen data to PSRAM. Keep the PSRAM helpers (`LvMemPsram.cpp`, `PsramJson.h`), and watch the `[MEM]` line in the serial log.

### Files to touch

- **Remove:** `FootballClient.cpp`, `UiFootball.cpp`, and their references. On Path B, also remove `Audio.cpp`.
- **Rewrite:** `sport_p4.ino` (tasks, Wi-Fi start-up). On Path B, also rewrite `BoardLvgl.cpp` and `esp_panel_drivers_conf.h`.
- **Edit:**
  - `AppConfig.h`: settings move to NVS, and the Italian time zone goes.
  - `F1Client.cpp`: off-season fallbacks.
  - `Ui.h`, `Ui.cpp`, `UiF1.cpp`: replay menu, Max highlight, setup button. On Path B, also the layout.
  - `lv_conf.h`: turn on the keyboard, text area, list and dropdown widgets.
- **Keep mostly as is:** `F1Live.cpp`, `DataModel.cpp`, `LvMemPsram.cpp`, `PsramJson.h`
- **Add:** a replay source (from af1-pit-wall's `F1Data.cpp`), a setup screen, a GitHub update checker, and a flash cache

### Arduino settings

**Both paths:**

- ESP32 core 3.3.x. The original author tested 3.3.12. Avoid 4.0, which breaks the display library.
- **ESP32_Display_Panel 1.0.4.** Version 2.0.0 came out November 26 and the code wasn't written for it. Install the ESP32_IO_Expander and esp-lib-utils versions that 1.0.4 asks for.
- LVGL 9.x, ArduinoJson 7.x
- Partition scheme: **16M Flash (3MB APP/9.9MB FATFS)**. It has the two 3MB app slots that updates need.
- The first build takes about 15 minutes.

**Path A (7B):** use the repo's settings: ESP32P4 Dev Module, Chip Variant "Before v3.00", PSRAM Enabled, Flash 16MB, USB Mode "Hardware CDC and JTAG".

**Path B (S3):**

- Board: ESP32S3 Dev Module
- PSRAM: OPI PSRAM
- Flash size: 16MB
- Flash through the USB-C port marked UART.
- Set "USB CDC On Boot" to Disabled so the serial log goes to that port.

## Schedule

Board-independent work comes first, so nothing waits on shipping and the board choice stays open.

| Date | Work | Done when |
|---|---|---|
| Dec 15 | Place orders. Set up the repo and Arduino with pinned library versions. Compile the original sketch unchanged. Remove football. | The toolchain builds it |
| Dec 15-17 | Replay source feeding the live screen. Off-season fallbacks. Max highlight. Single network task. | It compiles, and the replay logs sensible laps and gaps over serial on whichever board arrives first |
| Dec 17-19 | Flash the board. Get screen, touch and Wi-Fi working. On Path B, rewrite the display layer. | Standings load on the device |
| Dec 19-21 | Setup screen. On Path B, the 800×480 layout. On Path A, layout tweaks only. | Every screen fits and is readable |
| Dec 21-22 | Replay menu and replay map. Updates from GitHub. | One full race plays without crashing, and one update installs from a GitHub Release |
| Dec 22-23 | Night mode. Fit the case. Test on a phone hotspot as if it were a new house. | It joins a new network without reflashing |
| Dec 24 | Leave it running for several hours, including a power cut and a Wi-Fi drop. Then wrap it. | No crashes, and it recovers by itself |

### If time runs short, cut in this order

1. Live track map (keep the replay map)
2. Night mode
3. Replay menu: ship Abu Dhabi only
4. Replay detail: keep running order and gaps

**Don't cut:**

- The setup screen. Without it, he can't connect the display at home.
- The off-season fallbacks. Without them, the countdown is blank on Christmas.
- Updates from GitHub, unless he's comfortable flashing it over USB himself. Once it's at his house, they're the only way to send fixes after testing in February.

## Risks

| Risk | Plan |
|---|---|
| Not enough internal RAM on the S3 | Keep LVGL and JSON data in PSRAM, make one secure connection at a time, and remove the football task. Then drop the live track map. |
| Screen drift on the S3 while Wi-Fi is busy | Use the library's bounce buffer and test during downloads. If it still drifts, lower the pixel clock. |
| 7B doesn't arrive (Path A) | Switch to the S3 board you already have. Board-independent work isn't lost. |
| F1 changes or blocks its free feed | F1 put its archive behind an F1 TV login in October 2026, so this is real. Switch to OpenF1's paid live data, about €9.90 a month (from a third-party listing, not confirmed), and push the change through a GitHub update. |
| Live timing can't be tested before Christmas | The replay drives the same live screen, so most of it is tested. Check the feed itself during testing, February 24-27. |
| Jolpica changes behavior when 2027 data appears | The fallbacks cover empty responses. Check it once in early January. |
| Case arrives late | Gift the bare board and add the case later. |
| Case doesn't fit | The board works without it. |

None of this has been compiled or tested on a board yet. The plan is based on reading the code, live tests of the data sources, and the product listings.

## After Christmas

- **Early January:** confirm standings and the countdown still look right after Jolpica adds the 2027 season.
- **February 24-27:** watch live timing during testing, and push fixes through GitHub.
- **Before March 12:** check the 2027 driver codes and team colors (`coloreTeam` in the code), and push any fixes.

## Gift card note

> This is a live F1 display. Plug it in and follow the setup on screen (it needs a 2.4GHz Wi-Fi network). Until the season starts, it replays Max's 2026 wins and counts down to testing. It updates itself, and the code is yours to hack on: github.com/alanglinais7/f1-desk
