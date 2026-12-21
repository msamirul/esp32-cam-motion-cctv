# ESP32-CAM Motion Snapshot CCTV

A low-cost, DIY snapshot-style CCTV built on the AI-Thinker ESP32-CAM. When a PIR sensor detects motion, the camera saves a burst of JPEG images (10 by default) to an SD card. A small password-protected web page over Wi-Fi lets you browse the captured events from your phone or PC.

Designed to be cheap and easy to copy: build one trial unit first, then repeat for as many locations as you need (each unit gets its own `DEVICE_NAME`).

> **Status:** starter code, to be tested and tuned on real hardware. Issues and pull requests are welcome.

## Features
- Motion-triggered burst capture (configurable count, delay and cooldown)
- One folder per event, named by date and time (NTP time, Malaysia UTC+8 by default)
- Wi-Fi web viewer with HTTP basic authentication
- Still captures to SD if Wi-Fi is down
- Single `.ino` file, no extra libraries beyond the ESP32 Arduino core

## Hardware
| Part | Notes |
|------|-------|
| AI-Thinker ESP32-CAM (with OV2640) | needs PSRAM for best quality |
| ESP32-CAM-MB or USB-TTL programmer | for flashing |
| HC-SR501 PIR motion sensor | or any PIR with a 3.3V/5V digital output |
| microSD card (FAT32) | 8-32 GB is plenty |
| 5V power supply, at least 1A | weak power causes resets and failed captures |

## Wiring
| PIR | ESP32-CAM |
|-----|-----------|
| VCC | 5V |
| GND | GND |
| OUT | GPIO 13 |

The PIR output is 3.3V logic on most HC-SR501 boards, which is safe for the ESP32. Check yours before connecting.

## Setup
1. Install the Arduino IDE and add the ESP32 board package (Espressif).
2. Put `motion_cctv.ino` in a folder named `motion_cctv` (Arduino requires the folder name to match).
3. Select board **AI Thinker ESP32-CAM**.
4. Edit the settings at the top of the sketch: Wi-Fi name and password, web username and password (**change the defaults**), and `DEVICE_NAME`.
5. Insert the FAT32 SD card, upload, and open the Serial Monitor at 115200 baud to see the IP address.
6. Browse to `http://<device-ip>` and log in.

## Settings
| Setting | Default | Meaning |
|---------|---------|---------|
| `BURST_COUNT` | 10 | images per motion event |
| `BURST_DELAY_MS` | 100 | pause between images |
| `COOLDOWN_MS` | 5000 | wait before the next burst |
| `GMT_OFFSET_SEC` | 28800 | timezone (UTC+8) |

## Using several units
Flash each board with a different `DEVICE_NAME` and give each a fixed IP in your router so you can bookmark them.

## Security and privacy
- Change the default web password before connecting to your network.
- Do not expose the device directly to the internet. Use it on your home network or behind a VPN.
- Only record areas where you are allowed to, and follow local privacy laws.

## Known limitations
- HTTP only (no HTTPS) and basic authentication.
- No push notifications yet.
- Images are not deleted automatically when the SD card fills up.

## Ideas / roadmap
- Telegram or email alert with the first image
- Auto-delete oldest events when storage is low
- Deep-sleep mode with PIR wake-up for battery use
- Lower-power Wi-Fi reconnect handling

## License
MIT. See [LICENSE](LICENSE).
