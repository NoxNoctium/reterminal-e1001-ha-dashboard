# Development

## How it is built

Users only include `dashboard.yaml` and one file per room. Everything else is behind it:

| File | Task |
|---|---|
| `dashboard.yaml` | all settings with their defaults, and the list of parts below |
| `room.yaml`, `room_builtin.yaml` | one room each |
| `firmware/hardware.yaml` | everything specific to the E1001: screen, buttons, battery, charger, buzzer, deep sleep |
| `firmware/home_assistant.yaml` | values and answers from Home Assistant, and the entities on the device page |
| `firmware/cycle.yaml` | refreshing, turning pages, falling asleep: the steps that take time |
| `firmware/settings.yaml` | hands the settings to the C++ files |
| `firmware/fonts.yaml` | text and icon sizes |
| `firmware/cpp/logic.h` | calculations without screen and Home Assistant: time, night mode, moon, dew point |
| `firmware/cpp/data.h` | settings, rooms, answers, state |
| `firmware/cpp/questions.h` | which page asks what, and how the answers are read |
| `firmware/cpp/cycle.h` | what a button does, when to refresh, when to sleep |
| `firmware/cpp/canvas.h` | text, lines, icons, weather symbols |
| `firmware/translations/`, `firmware/cpp/translations.h` | all texts, one file per language, see [translations.md](translations.md) |
| `firmware/cpp/page_*.h`, `screen.h` | one file per page, and the frame around them |

ESPHome copies `firmware/cpp` into the build and includes the files after its own code. That is why they can use the IDs from the
YAML files.

Some rules keep this simple:

- **Home Assistant delivers, the device decides.** The templates in `home_assistant.yaml` only pick data. What is today, late, damp
  or severe is decided in C++, by the device's own clock.
- **Every page asks for its own data when it is shown.** On battery, this keeps the time awake short.
- **One place decides about sleep:** `tick()` in `cycle.h`. It does nothing while something is still going on.
- **Only `hardware.yaml` knows the device.** The tests replace it with `tests/hardware.yaml`.

[requirements.md](requirements.md) lists what the dashboard has to do and how each point is checked.

## Tests

```
g++ -std=c++20 -o /tmp/logic tests/logic.cpp && /tmp/logic    # calculations, one second
uv run tests/translations.py                                 # texts, one second
uv run tests/screens.py                                      # everything else, about one minute
```

`screens.py` builds the dashboard as a program for the computer, starts a real Home Assistant with a demo home and goes through a
day: first start, all pages, warnings, deep sleep, night, empty battery, Home Assistant gone. It compares every picture with
`tests/expected`. The demo home stands still at one moment, so that the pictures are always the same.

After an intended change of the screen, run it with `--accept` and look at the changed pictures before you commit them. The README
shows some of them.

It needs [uv](https://docs.astral.sh/uv/), a C++ compiler, mosquitto and libfaketime, on Debian and Ubuntu:
`apt install g++ mosquitto faketime`. The first run also downloads ESPHome and Home Assistant.

GitHub runs all tests after every push and builds the firmware for the device.

## Releases

Users who set `ref: main` get every change with their next installation, so `main` must always work: push only what has passed
all tests. Once a state has proven itself on a real device, a tag such as `v2.0` lets users stay on it.

For a new ESPHome version, change the number in `tests/screens.py` and in the workflow. Raise `min_version` in `dashboard.yaml`
only if a new feature needs it.
