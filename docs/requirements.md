# Requirements

What the dashboard has to do, independent of how it is built. Every change must keep these. The last column says how each
one is checked:

- **screens**: `tests/screens.py`, the firmware on a computer together with a real Home Assistant
- **logic**: `tests/logic.cpp`, calculations only
- **device**: only a real reTerminal can show it. *Open* means that nobody has confirmed it yet.

## Installation

| | Requirement | Checked by |
|---|---|---|
| I1 | Runs on the reTerminal E1001: 800 x 480, black and white, landscape, hardware v1.0 to v1.2 | device (v1.2) |
| I2 | The user keeps only a short YAML with their own names; ESPHome loads the rest from GitHub. It stays valid across versions | firmware build |
| I3 | Everything optional can be left out: warnings, calendar, list, outdoor thermometer, built-in sensor | firmware build |
| I4 | English or German on the screen, both complete. Another language only needs a text file, English fills its gaps. English in code and documentation | screens, `tests/translations.py` |
| I5 | MIT license; the repository contains no fonts, no firmware and no personal data | review |

## Dashboard

| | Requirement | Checked by |
|---|---|---|
| D1 | Header: date, time of the last update, plug symbol on USB power, otherwise battery level and refresh interval | screens |
| D2 | Current weather: symbol, text, temperature, humidity, wind, air pressure, UV index | screens |
| D3 | Moon: its current shape, and whether it is new, waxing, full or waning | screens, logic |
| D4 | Forecast for five days: symbol, highest and lowest temperature, precipitation | screens |
| D5 | Up to six rooms in the order of the YAML: name, age of the value, temperature, humidity. Up to three rooms are shown larger | screens |
| D6 | A warning symbol instead of the values when a thermometer is unavailable or was silent for more than 6 hours | screens |
| D7 | Black bar with the most severe weather warning, its end and the number of others. Every level counts, but only warnings that are in force | screens |
| D8 | Black bar with labelled devices that are offline. Devices without a battery sensor are left out, they may just be unplugged | screens |
| D9 | Ventilation tip for rooms with at least 60 % humidity, if the outside dew point is 3 °C lower and it is not warmer outside; or from 25 °C, if it is 2 °C cooler outside. Never while it rains, snows, hails or thunders. Can be switched off | screens, logic |
| D10 | Names Zigbee devices whose battery is at 15 % or less or reported as low, each device once | screens, logic |
| D11 | Tip and battery note share the bottom left: both without a black bar, one of them next to one bar (the tip first), none next to two | screens |

## Other pages

| | Requirement | Checked by |
|---|---|---|
| P1 | Next 24 hours: temperature curve, precipitation, a symbol every three hours, change of day | screens |
| P2 | Ten days, with the UV index from 1 | screens |
| P3 | Each room: temperature of the last 24 hours and 7 days with lowest and highest value, gaps where the sensor was silent | screens |
| P4 | Appointments of the next seven days and open items of a list. The page only exists if one of them is configured | screens |
| P5 | The pages form a circle in the order above, so left from the dashboard opens appointments and list | screens |

## Buttons

| | Requirement | Checked by |
|---|---|---|
| B1 | Left and right turn the page, green refreshes and returns to the dashboard | screens |
| B2 | One minute after the last button the dashboard returns | screens |
| B3 | In deep sleep every button wakes the device, left and right open their page | screens, device (open) |
| B4 | Holding green for three seconds keeps the device awake for 30 minutes, also while it wakes up; the header says until when. Again: stop | screens, device (open) |

## Power supply

| | Requirement | Checked by |
|---|---|---|
| E1 | Notices USB power by itself; a setting overrides it, because hardware before v1.2 cannot | screens, device |
| E2 | USB power: always awake, refresh every 5 minutes | screens |
| E3 | Battery: refresh every 30 minutes, deep sleep in between | screens, device |
| E4 | Night mode from 23:00 to 5:00, only on battery: off, hourly (default) or pause, chosen in Home Assistant | screens, logic |
| E5 | At 5 % the screen only asks to charge, without needing Home Assistant. The dashboard returns above 15 % or with USB power | screens, device (open) |
| E6 | Awake as short as possible: each page asks only for its own data, Wi-Fi reconnects without searching, at most 30 seconds of waiting for Home Assistant. A sensor reports the awake time | screens, device (open) |

## When something fails

| | Requirement | Checked by |
|---|---|---|
| F1 | Without Home Assistant the last picture stays, its header tells how old it is. Only if there is none, the screen says that the connection is missing | screens |
| F2 | If Home Assistant is connected but answers nothing, the screen says which setting is missing | screens |
| F3 | A wrong entity ID only affects its own part of the screen | screens |
| F4 | A late answer never appears on another page | screens |
| F5 | Characters the font does not have, such as emojis, are left out | screens |
| F6 | An inserted microSD card does not garble the picture | device |

## Home Assistant

| | Requirement | Checked by |
|---|---|---|
| H1 | Entities of the device keep their names: Battery, Mains power, Awake time, Night mode, Ventilation tip, Warning sound, Test warning sound, Temperature, Humidity, Temperature offset on battery, Temperature offset on USB power | screens, firmware build |
| H2 | Warning sound: off by default; once when a warning of level 3 or 4 appears, never at night | screens |
| H3 | The built-in sensor can be a room. Two offsets, for battery and USB power, correct it without a new installation | firmware build, device |
| H4 | Works with and without encryption | firmware build |
