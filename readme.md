# Hyperk with daylight control

**A fork of [Hyperk](https://github.com/awawa-dev/Hyperk) that keeps the ambient light off during the day.**

The LED strip behind your TV is welcome at night and pointless at noon. This fork works out sunrise and sunset from coordinates you enter once, and lets the HyperHDR picture stream reach the LEDs only while it is dark outside. Everything else about Hyperk stays as it is.

- Location by place name, looked up once in your browser
- Choose when it counts as dark, from sunset down to astronomical twilight, and shift either edge by minutes
- One interface: **Daylight** sits in the menu next to Home, Settings and Stats, on the normal address of the device
- Update button that fetches the newest release of this fork for your board, plus a firmware upload by hand
- Falls back to normal behaviour whenever the time or the location is missing, so it cannot leave you in the dark

[Jump to the details](#daylight-control) · [Download the firmware](../../releases)

<img src="resources/img/daylight-ui.png" alt="The daylight settings page" width="480">

## Daylight control

This fork teaches Hyperk one rule: **the LED strip only follows the TV when it is actually dark outside.**

The device fetches the time over NTP and calculates sunrise and sunset for the coordinates you configure. At night the HyperHDR stream passes through untouched. During the day it is discarded, the firmware sees no signal and switches the LEDs off after the usual stream timeout.

The clock comes from the network. The device asks a time server, `pool.ntp.org` by default, and keeps nothing but UTC. It never learns a time zone and never needs one, because sunrise and sunset are computed in UTC from your coordinates and compared against UTC. The same firmware therefore works anywhere on earth without being told where "here" is. The settings page converts the times to the time zone of whoever is reading.

It is a filter, not a light switch. The LEDs light up because HyperHDR sends a picture, so the TV has to be running. With the TV on, the strip comes to life within about five seconds of nightfall and goes dark again a few seconds after sunrise. With the TV off nothing happens either way. Nothing is sent to any server: the sun position is computed on the device from your coordinates and the clock.

### Settings page

Open the interface of the device as usual, `http://hyperk.local/`, and choose **Daylight** in the menu. The direct address is `http://hyperk.local/daylight.html`. The page uses the styling, the dark theme and the navigation bar of the main Hyperk interface.

The pages of the main interface are compiled into the closed part of the firmware and cannot be edited. The firmware therefore hooks into the web server underneath them and adds a **Daylight** entry to their menu while a page loads, so Home, Settings, Stats and Daylight link to each other. There is one interface on one address. Every stock page can still be opened untouched by adding `?raw=1` to its address.

A browser keeps the pages of the stock interface for a long time. If it knew the device before this firmware, it may show the old menu once more; reload the page and the entry is there.

| Card | What you do there |
| :--- | :--- |
| Status | See whether it is dark, whether the stream is allowed, and the next sunrise and sunset in your local time. Three buttons force the gate open or shut for testing. |
| Location | Search a place and pick it from the list, then save. The name comes from the search and cannot be edited, so it always matches the coordinates behind it. A preview shows the resulting sun times. |
| Rules | Switch the whole feature on, pick when it counts as dark, and shift both edges by minutes. |
| Time server | The NTP server the clock comes from. Only worth touching if your network blocks the public ones. |
| Firmware update | Press Check to look for a newer release of this fork, then Install Update. The page picks the file built for your board by itself; the browser downloads it from GitHub and hands it to the device, so the browser needs internet access. If the newest release is already running, the button reads Install again and writes it once more. A `.bin` file can also be uploaded by hand. The update on the stock Settings page installs the upstream firmware instead, which has no daylight control. |

The place search runs in your browser against the free Open-Meteo geocoding service, so the device itself needs no internet access beyond NTP.

Each card saves on its own, so a change to the rules does not touch the location and the other way round.

**When it counts as dark** is configurable. The default is civil twilight, six degrees below the horizon, which is roughly half an hour after the sun sets. Sunset itself, nautical and astronomical twilight are also offered, and the two offset fields shift each edge by up to six hours in either direction.

### Good to know

- Set the static colour in the main interface to black, otherwise the LEDs show that colour instead of going dark during the day.
- Without a time sync or without a location the firmware stays out of the way and the LEDs behave exactly as before.
- During a firmware update the LEDs go dark. The page first waits about ten seconds, with a countdown, until they are off, and only then sends the firmware. The device drops the picture stream for that time, because an ESP8266 cannot show the TV picture and take an upload at once. They come back by themselves after the restart.
- Only the network stream is gated. USB serial streaming and switching the device on through Home Assistant are unaffected.
- Built for ESP8266 and ESP32 boards with the async web server. On the ESP32-S2 and the Pico the feature is compiled out and those boards behave exactly as before.

### Programmable interface

| Request | Answer |
| :--- | :--- |
| `GET /api/daylight` | Status as JSON. Add `?at=<unix epoch>` to ask what the rule would do at another moment, or `?lat=&lon=&altitude=` to try a location without saving it. |
| `POST /api/daylight` | Takes the same fields as ordinary form parameters, for example `override=block` or `lat=48.14&lon=11.58`. `clearLocation=1` forgets the stored place; the settings page has no button for that because a new search simply replaces it. |
| `GET /api/ping` | Answers `ok`. Useful to check that the device responds at all. |
| `POST /api/daylight_pause` | `seconds=120` drops the LED stream for that long, at most 300, `seconds=0` lets it through again. The settings page calls it before an update. |
| `POST /api/daylight_update` | Takes a firmware file as a normal file upload, in the form field `update`. |

The API answers on port 80, the address of the interface itself.

### Installing it the first time

The stock firmware offers no file picker, so the very first install needs one of these two routes.

**Over the network.** The device does accept an upload on its own `/ota` address, the interface simply never offers it. Download `OTA_Hyperk_<version>_esp8266.bin` from the release page and send it, replacing the address with your device and the size with the real byte size of the file you downloaded:

```
curl -F "update=@OTA_Hyperk_0.0.6_esp8266.bin;filename=firmware.bin" \
     -H "hyperk-ota-firmware-name: OTA_Hyperk_0.0.6_esp8266.bin" \
     -H "hyperk-ota-firmware-size: 493264" \
     http://hyperk.local/ota
```

The file name must contain the board name, `esp8266`, and the size must match the file exactly, otherwise the device rejects it.

**Over USB.** Take `Hyperk_<version>_esp8266.bin` and write it to address `0x0`, either with `esptool` or with the browser based tool at [espressif.github.io/esptool-js](https://espressif.github.io/esptool-js/). Do not erase the flash first, that would wipe your WiFi credentials and LED configuration.

```
esptool --chip esp8266 --port /dev/ttyUSB0 write_flash 0x0 Hyperk_0.0.6_esp8266.bin
```

Afterwards every update goes through the **Firmware update** card on the Daylight page.

### Building a release

Change the first line of `.github/daylight-release-tag` to a new tag such as `daylight-v20` and push. The workflow builds **every supported board**, the ESP8266, the whole ESP32 family, the custom boards and the Pico, and publishes them together under **Releases**. Pushing a tag named `daylight-v*` or starting **Actions → Release Daylight Firmware → Run workflow** does the same.

> [!NOTE]
> The **ESP32-C2** is currently not built. It is the only board PlatformIO compiles through ESP-IDF, and that builder is incompatible with SCons 4.9 and newer, so the link step fails with `No module named 'SCons.Tool.FortranCommon'`. The cause is upstream, not in this code, and pinning an older SCons did not help. The board is left out of both workflows for now. To try it again, add a group with `boards: "esp32c2"` back to the matrix in `.github/workflows/build.yml` and `release.yml`.

Before a release, run the browser test. It plays the device on this computer with the real pages of the stock interface and checks the menu, the way back and forth, saving and the update button:

```
python3 test/web/extract_stock_pages.py 0.0.6 /tmp/stock
node test/web/menu_test.js /tmp/stock
```

To try a build on one board first, use a tag such as `daylight-v20-test1` and add the line `only: esp8266` to the file. That builds this board alone and publishes it as a pre-release. Devices on a regular release are not offered it; a device that runs a test build is offered the next test build and the next regular release.

The workflow also inspects the finished ESP8266 image (`scripts/check_entry_points.py`) and stops if a function starts with data instead of code or the hook into the web server is missing. A faulty image of that kind once made the device restart forever without any build error.

The update button reads the branches `firmware` and `firmware-test`, which the workflow overwrites with every release. Do not delete them.

Each board ships as `OTA_Hyperk_<version>_<board>.bin` for updates over the network and `Hyperk_<version>_<board>.bin`, a `.uf2` on the Pico, for a first flash over USB. ESP32 boards additionally get a `_factory.bin` that contains the bootloader and partition table for a completely empty chip.

---

The rest of this page documents Hyperk itself and is taken from the upstream project.

## Hyperk

Hyperk is a minimalist, high-performance uni-platform WiFi/Ethernet LED driver for ESP8266, ESP32 (S2, S3, C2, C3, C5, C6), Raspberry Pi Pico W (RP2040, RP2350). Designed as a lightweight and streamlined component that avoids unnecessary complexity, it delivers low‑latency performance and integrates smoothly with platforms such as HyperHDR, while offering essential home‑automation capabilities through a clean, modern codebase.

## Installation

The firmware can be flashed directly from your browser:
**[hyperk.hyperhdr.org](https://hyperk.hyperhdr.org)**

> [!TIP]
> Once installed, you can also perform OTA updates directly through the local **Web GUI**.
> That page installs releases of the upstream project only. To put **this fork** on a
> device, follow [Installing it the first time](#installing-it-the-first-time).

---

## Supported Hardware

- **Espressif:** ESP8266, ESP32, ESP32-S2, ESP32-S3, ESP32-C2, ESP32-C3, ESP32-C5, ESP32-C6, WT32-ETH01
   - Initial support for custom boards: GLEDOPTO, DOMRAEM, Athom/IoTorero including LAN8720 chipset  
   
- **Raspberry Pi Pico W:** RP2040, RP2350

Includes support for multi-segment (board-dependent), power-relay control, and HyperSerial (USB serial port communication).

## Supported LED Types

- **NeoPixel RGB:** WS2812b and compatible.
- **NeoPixel RGBW:** SK6812 (includes white channel calibration known from HyperSerial).
- **DotStar SPI:** APA102 and high-speed clocked LEDs.

## Manual

👉 [https://wiki.hyperhdr.eu/Hyperk](https://wiki.hyperhdr.eu/Hyperk)

## Integration

- **HyperHDR WiFi:** Dedicated Hyperk driver. Also works via its native `DDP`, `udpraw`, and `WLED` drivers.
- **HyperHDR Serial Port:** HyperHDR Adalight USB serial communication variant (AWA protocol).
- **Home Assistant:** Automatic discovery with support for power on/off, color, and brightness control.

|      HyperHDR      |   Home Assistant   |
|--------------------|--------------------|
| [![1](https://github.com/user-attachments/assets/ab252845-50da-4985-96be-d1da7bfd522d)](https://github.com/user-attachments/assets/ab252845-50da-4985-96be-d1da7bfd522d) | [![2a](https://github.com/user-attachments/assets/b3097b11-249a-4a66-9cff-bcdd70f28e87)](https://github.com/user-attachments/assets/b3097b11-249a-4a66-9cff-bcdd70f28e87) |


## Network Services

| Service | Port | Protocol / Description |
| :--- | :--- | :--- |
| Web GUI | 80 | Device configuration |
| UDP DDP | 4048 | DDP listener |
| UDP RealTime | 21324 | Real-time stream listener |
| UDP Raw RGB | 5568 | Raw color stream listener |
  
<small>LEDs turn off automatically 6.5s after stream loss.</small>

---
*Developed for performance. Optimized for HyperHDR. [Privacy & Technical Note](https://awawa-dev.github.io/hyperk/privacy.html)*
