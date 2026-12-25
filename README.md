# reTerminal E1001 dashboard for Home Assistant

A weather and room climate dashboard for the [Seeed Studio reTerminal E1001](https://wiki.seeedstudio.com/getting_started_with_reterminal_e1001/)
(7.5" e-paper, landscape), written in plain ESPHome YAML. The on-screen language is English or German, and
[another language](docs/translations.md) only needs a text file.

You only keep a small configuration with your own names and sensors. ESPHome loads the rest from this repository.

For the larger reTerminal E1003 with touch screen, see
[reterminal-e1003-ha-dashboard](https://github.com/NoxNoctium/reterminal-e1003-ha-dashboard).

| Dashboard | Next 24 hours |
|---|---|
| ![Dashboard with ventilation tip and weak battery](tests/expected/dashboard.png) | ![Temperature and precipitation by the hour](tests/expected/hours.png) |
| **Ten-day forecast** | **Room history** |
| ![Forecast for ten days](tests/expected/days.png) | ![Temperature history of one room for 24 hours and 7 days](tests/expected/room.png) |
| **Appointments and list** | **Two black bars** |
| ![Calendar for seven days next to a shopping list](tests/expected/lists.png) | ![Severe weather warning and an offline device](tests/expected/two_bars.png) |

*German screen, drawn by the automatic tests with sample data.*

> **Status:** version 1 runs on an E1001 with hardware v1.2. The current version is rebuilt inside, with the same functions and the
> same configuration. It passes all [tests](docs/development.md#tests) on a computer, but nobody has confirmed it on the device yet.
> Waking up with the buttons, battery life and the buzzer are also still unconfirmed.

## Features

- Current weather and a forecast for up to ten days from any Home Assistant `weather` entity with a daily forecast
- Temperature and humidity of up to six rooms, one of them from the built-in sensor if you like
- Warning symbol instead of the values when a thermometer is unavailable or was silent for more than 6 hours
- Temperature and precipitation for the next 24 hours, hour by hour
- Temperature history of each room for 24 hours and 7 days
- Severe weather warnings of the German weather service (DWD)
- Ventilation tip: which rooms benefit from outside air right now
- Humidity, wind, air pressure, UV index and the current moon phase
- Appointments of the next seven days and a to-do or shopping list from Home Assistant
- Notice when Zigbee devices have a weak battery or important devices are offline
- Optional sound for severe weather
- Adapts to the power supply:

| | USB power | Battery |
|---|---|---|
| Refresh | every 5 minutes | every 30 minutes, deep sleep in between. Less often at night, see [Night mode](#night-mode) |
| Buttons | react at once | wake the device and open their page |
| Header | time of the last update | time of the last update, interval and battery level |

If Home Assistant cannot be reached, the last picture stays on the screen, on battery and on USB power. Its header shows how old
it is.

## Buttons

| Button | Effect |
|---|---|
| Left, right | go through the pages: dashboard, next 24 hours, ten-day forecast, history of each room, appointments and list |
| Green | refresh and back to the dashboard |
| Green, held for three seconds | on battery: stay awake for 30 minutes, for logs and updates over Wi-Fi. Again: stop |

The pages form a circle, so the left button goes straight from the dashboard to appointments and list.

One minute after the last button, the screen returns to the dashboard. On battery, the device then goes to sleep.

## Requirements

- Home Assistant with the ESPHome Device Builder add-on, ESPHome 2026.12 or newer
- A `weather` entity, for example from [dwd_weather](https://github.com/FL550/dwd_weather) (HACS) for Germany.
  The *DWD Weather Warnings* integration built into Home Assistant has no forecast.
- Thermometers. For Zigbee2MQTT, enable `last_seen`, so that silent sensors are detected:
  1. In Zigbee2MQTT, set `advanced.last_seen` to `ISO_8601` and restart it.
  2. In Home Assistant, open each thermometer's device page and enable its *Last seen* entity. It is disabled by default.

## Setup

Flashing replaces the factory firmware. Use a USB data cable for the first installation.

1. In ESPHome Device Builder, create a new device named `reterminal-e1001` for the ESP32-S3 and skip the installation.
2. Edit it and replace its content with [`example.yaml`](example.yaml). Enter your weather entity and your rooms. Copy the
   generated `api` and `ota` blocks back in if you want encryption and an update password.
3. Slide the power switch on the back to **ON** and install over USB. Later updates work over Wi-Fi. If the browser cannot
   connect, download the firmware in the *factory* format and write it to address `0x0` with Espressif's
   [Flash Download Tool](https://docs.espressif.com/projects/esp-test-tools/en/latest/esp32s3/production_stage/tools/flash_download_tool.html).
4. Add the discovered device in Home Assistant.
5. Open the device's options in the ESPHome integration and enable **Allow the device to perform Home Assistant
   actions**. All data comes this way. Without it, the screen only says "Home Assistant does not answer".
6. Press the green button.

## Configuration

Set these under `substitutions` in your own configuration. You only need the ones you want to change:

| Name | Default | Meaning |
|---|---|---|
| `language` | `en` | `en` or `de`, see [translations](docs/translations.md) |
| `weather_entity` | `weather.home` | the `weather` entity |
| `warning_entity` | empty | sensor with the current warning level, see [Weather warnings](#weather-warnings) |
| `stale_after_hours` | `"6"` | hours of silence before the warning symbol appears |
| `refresh_mains` | `5min` | refresh interval on USB power |
| `refresh_battery` | `30min` | refresh interval on battery |
| `night_from`, `night_until` | `"23"`, `"5"` | hours of the [night mode](#night-mode) |
| `calendar_entity` | empty | `calendar` entity, see [Appointments and list](#appointments-and-list) |
| `todo_entity` | empty | `todo` entity, for example a shopping list |
| `battery_empty_at` | `"5"` | percent at which the screen only asks to charge the battery |
| `offline_label` | `reterminal` | Home Assistant label of the devices to watch |
| `power_supply` | `auto` | `auto` detects USB power, `usb` or `battery` set it by hand |

Each room is one line under `packages`, in the order of the screen:

```yaml
      - { path: room.yaml, vars: { name: Bedroom, entity: bedroom_thermometer } }
```

This reads `sensor.bedroom_thermometer_temperature`, `..._humidity` and `..._last_seen`, as Zigbee2MQTT names them. For
other sensors, give the full entity IDs:

```yaml
      - path: room.yaml
        vars:
          name: Attic
          entity: attic                       # any unique name
          temperature: sensor.attic_temp
          humidity: sensor.attic_rh
          last_seen: sensor.attic_last_seen   # optional, a timestamp sensor
```

### Appointments and list

Set `calendar_entity`, `todo_entity` or both to get a page with the appointments of the next seven days and the open items of a
list. Without them, the page does not exist. Emojis are left out, as the font does not have them.

### Weak batteries

The dashboard names Zigbee devices whose battery is at 15 % or less, or that report a low battery. This needs no setup and
covers Zigbee2MQTT (all devices of the MQTT integration) and ZHA.

### Offline devices

Tell Home Assistant which devices matter by giving them a label:

1. Under *Settings > Areas, labels & zones > Labels*, create the label `reterminal`.
2. Open a device under *Settings > Devices & services > Devices*, edit it and add the label. Repeat this for each device.

The screen shows a black bar with the names of all labelled devices that are offline. Devices without a battery sensor are
left out: they run on mains power and may simply be unplugged. No new installation is needed when you
change the labels. A device counts as offline when Home Assistant reports all of its entities as *unavailable*. You can also
label single entities. An entity that belongs to no device is always watched.

For Zigbee2MQTT devices, turn on `availability` in the Zigbee2MQTT settings. Home Assistant does not notice otherwise that
they are gone.

### Weather warnings

For Germany, add the integration *Deutscher Wetterdienst (DWD) Weather Warnings* to Home Assistant and set `warning_entity` to
its sensor for the current warning level. A black bar then shows the most severe warning, when it ends and how many more there
are. It shows every current warning from level 1, for example frost.

The built-in buzzer can sound when a warning of level 3 or 4 (severe weather) appears. This is off by default. On the device page
in Home Assistant, press *Test warning sound* to hear it and turn on *Warning sound* if you like it. It sounds once and stays
quiet during the hours of the night mode. On battery it can come up to 30 minutes late, because the device sleeps.

### Ventilation tip

Mark the outdoor thermometer with `outdoor: true`:

```yaml
      - { path: room.yaml, vars: { name: Outside, entity: outside_thermometer, outdoor: true } }
```

| Tip | Shown for a room when |
|---|---|
| Ventilation recommended | its humidity is at least 60 %, the outside dew point is at least 3 °C lower, and it is not warmer outside |
| Ventilation recommended (cools) | it is at least 25 °C inside, at least 2 °C cooler outside, and the outside dew point is not higher |

The dew point tells how much water the air really holds, so the tip is also right when cold outside air has a high relative
humidity. There is no tip while the weather entity reports rain, snow, hail or a thunderstorm. Turn it off with the switch
*Ventilation tip* on the device page in Home Assistant; it takes effect with the next refresh.

The tip and the note about weak batteries share the space at the bottom left. Next to one black bar there is only room for one of
them, and the tip goes first. With two bars there is none.

### Night mode

On battery, the device can refresh less often between 23:00 and 5:00. Choose *Night mode* on its page in Home Assistant:

| Option | Refresh at night | Refreshes per day |
|---|---|---|
| Off | every 30 minutes | 48 |
| Hourly (default) | every hour | 42 |
| Pause | none until 5:00 | 37 |

The header then shows the time of the next update. The buttons still work at night. On USB power, the night mode does nothing.

The device only accepts new settings while it is awake: connect USB, or hold the green button for three seconds first.

### Room history

The history comes from Home Assistant's long-term statistics. A new sensor needs a few minutes before the first values
appear. Sensors without a `state_class` have no statistics and therefore no history.

### Built-in sensor

The reTerminal has its own temperature and humidity sensor (Sensirion SHT4x). Use it for the room the device is in,
instead of a separate thermometer:

```yaml
      - { path: room_builtin.yaml, vars: { name: Living room } }
```

The values also appear in Home Assistant as *Temperature* and *Humidity* of the device. For the history, the dashboard
expects the entity `sensor.reterminal_e1001_temperature`. If yours has a different name, add
`temperature: sensor.your_name` to the `vars`.

The electronics can warm up the sensor, especially on USB power, where the device never sleeps. The device page in Home
Assistant therefore has two correction values, which take effect without a new installation:

| Number field | Initial value |
|---|---|
| Temperature offset on battery | 0 °C |
| Temperature offset on USB power | -3 °C |

The initial values are estimates. The second one is based on a user of the sister model E1002, who
[measured about 3 °C too much](https://github.com/hrabanazviking/muse-gadget-sdk/pull/1). To find your own:

1. Put a thermometer you trust next to the device for a few hours, once on battery and once on USB power.
2. Add the difference to the number field: if the reTerminal shows 1.5 °C too much, lower the offset by 1.5.

The humidity is corrected automatically along with the temperature. The device only accepts changes while it is awake, so
set both values while it is connected to USB.

### USB power

`power_supply: auto` needs hardware v1.2 or newer. Seeed replaced the charger chip in that version, and only the new one tells
the device about USB power ([schematic](https://files.seeedstudio.com/wiki/reterminal_e10xx/res/202004307_reTerminal_E1001_V1_2_SCH_251120.pdf)).
On older hardware the dashboard assumes battery, even on USB. If the plug symbol does not appear in the top right corner while
USB is connected, set `power_supply` to `usb` or `battery` yourself.

### Updates and versions

With `ref: main`, each installation loads the current state of this repository, at most once a day. If you would rather decide
yourself when to update, set `ref` to the full ID of a [commit](https://github.com/NoxNoctium/reterminal-e1001-ha-dashboard/commits/main).
That is also the way back if an update causes trouble. This is version 1, the last state before the firmware was rebuilt:

```yaml
    ref: e5ebfb7341926d42a3bc8e68ed01d039fe588bcc
```

### Encryption

Without further settings, the connection to Home Assistant and updates are not encrypted. To change that:

1. In ESPHome Device Builder, open the device's *api* section and choose *Enable encryption*, or add a key yourself. Install.
2. Home Assistant usually takes over the key from ESPHome Device Builder. If it asks for the key, copy it from the YAML.
3. From now on, updates are encrypted too. To refuse any other update, add this and install once more:

```yaml
ota:
  - platform: esphome
    encryption:
```

## Hardware

| Part of the reTerminal E1001 | Used for |
|---|---|
| 7.5" e-paper, 800 x 480 | the dashboard, in black and white. The panel can show four grey levels, but ESPHome 2026.12 does not support them |
| Three buttons | pages, refresh, wake up |
| Temperature and humidity sensor (SHT4x) | a room, see [Built-in sensor](#built-in-sensor) |
| 2000 mAh battery, charger | battery level, detecting USB power |
| Wi-Fi | Home Assistant, updates |
| Buzzer | optional sound for severe weather |
| Green LED, microphone, Bluetooth | not used |
| microSD slot | switched off, because an inserted card [garbles the picture](https://github.com/esphome/esphome/issues/23367) otherwise |
| Clock chip (PCF8563, needs a CR1220 coin cell) | not used, the time comes from Home Assistant |
| Expansion header (3.3 V, I²C, UART, GPIO2, GPIO46) | not used, free for more sensors |

## Good to know

- **Landscape only:** the stand and the wall mount of the E1001 only fit landscape.
- **Battery life:** estimated at one and a half to four months, not measured. Nearly all of it goes into the seconds the device is
  awake. The sensor *Awake time* in Home Assistant shows how long the previous wake-up took.
- **After replacing the router** or changing its address range, the device may keep its old network address for up to 12 hours. Slide
  the power switch off and on to get a new one at once.
- **Empty battery:** at 5 % the screen shows a large notice instead of the dashboard. The limit is not lower because the voltage
  can collapse when Wi-Fi starts, before the notice is drawn. The dashboard returns with USB power or above 15 %.
- **Plugging in USB** does not wake the device. It notices USB power at the next refresh or when you press a button.
- **Logs and updates over Wi-Fi** need a device that is awake. Plug in USB and press the green button, or hold the green button
  for three seconds. The header then says how long the device stays awake.

## Development

[docs/development.md](docs/development.md) explains how the project is built and tested, and [docs/requirements.md](docs/requirements.md)
what it has to do. Changes are welcome.

## License

[MIT](LICENSE). Parts are based on [vcanuel/reterminal-e1003-ha](https://github.com/vcanuel/reterminal-e1003-ha), also
MIT, see [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

This repository contains no fonts and no firmware. The build downloads [Inter](https://github.com/rsms/inter) and
[Material Design Icons](https://github.com/Templarian/MaterialDesign-Webfont). A compiled firmware also contains
ESPHome's C++ code, which is licensed under the GPLv3. That matters if you distribute firmware files.
