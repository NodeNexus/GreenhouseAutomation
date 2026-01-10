# Greenhouse controller

Cools, waters and lights a small greenhouse by itself, with a page for when you want to take over.

**[Try it in your browser](https://nodenexus.github.io/GreenhouseAutomation/)**

[![Greenhouse controller, shown in its browser demo](https://nodenexus.github.io/GreenhouseAutomation/preview.png)](https://nodenexus.github.io/GreenhouseAutomation/)

## What it does

- Starts the fan at 30 °C and stops it at 27 °C.
- Waters when the soil drops below 35% and stops at 55%.
- Never runs the pump for more than 30 seconds at a time, then lets the water soak in for five minutes.
- Pauses watering when the soil probe is unplugged, so a loose wire cannot flood the bed.
- Lets you force the fan, pump or light on or off from the page.

## Parts

- ESP32 dev board
- DHT22
- Capacitive soil moisture probe
- 3-channel relay or MOSFET board
- Fan, small pump and grow light with their own supply

## Wiring

| Part | Pin | Board | Note |
|---|---|---|---|
| DHT22 | DATA | GPIO4 |  |
| Soil probe | AOUT | GPIO35 | power it from 3.3 V |
| Fan relay | IN | GPIO19 |  |
| Pump relay | IN | GPIO18 |  |
| Light relay | IN | GPIO5 |  |

Give the fan, pump and light their own supply. Join its ground to the ESP32 ground.

## Build it

1. Open `GreenhouseAutomation.ino` in the Arduino IDE and change `AP_PASSWORD` near the top (8 characters or more).
2. Choose the board **ESP32 Dev Module** and upload.
3. Join the Wi-Fi network `Greenhouse-ESP32` with your phone and open <http://192.168.4.1>.
4. Calibrate the soil probe: note its millivolts in dry air and in a glass of water, and put them in `SOIL_DRY_MV` and `SOIL_WET_MV`.

Libraries, from the Arduino Library Manager: ESP Async WebServer 3.12.1, Async TCP 3.6.1, ArduinoJson 7.4.3, DHT sensor library 1.4.7, Adafruit Unified Sensor 1.2.0.

## Settings

At the top of `GreenhouseAutomation.ino`:

| Setting | Default | What it does |
|---|---|---|
| `FAN_ON_C`, `FAN_OFF_C` | 30, 27 | Fan start and stop temperature. |
| `WATER_BELOW_PCT`, `WATER_UNTIL_PCT` | 35, 55 | Soil moisture that starts and stops watering. |
| `PUMP_MAX_RUN_MS`, `PUMP_REST_MS` | 30 s, 5 min | Longest run, and the pause after it. |
| `SOIL_DRY_MV`, `SOIL_WET_MV` | 2600, 1100 | Probe calibration. |

## Tested

The sketch compiles for the **ESP32 Dev Module** (esp32:esp32 4.0.0), and GitHub compiles it again on every push. The code was rewritten in December 2026 and has not run on a real board since. Check the wiring and try it without a load first.

## Good to know

- Outputs are active high. Many relay boards switch on a low signal, so check yours before connecting a load.
- Settings changed on the page are not kept after a power cut. The board starts in automatic mode.

## Licence

[MIT](LICENSE)
