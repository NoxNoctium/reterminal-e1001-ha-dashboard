#!/usr/bin/env -S uv run
# /// script
# requires-python = ">=3.13"
# dependencies = ["aiohttp", "aioesphomeapi==46.30.0", "pillow"]
# ///
"""Runs the dashboard on this computer together with a real Home Assistant and compares what it draws with tests/expected.

    uv run tests/screens.py            compare; differences end up in tests/output
    uv run tests/screens.py --accept   take over the new pictures, after looking at them
    uv run tests/screens.py --language fr   only draw them in another language, into tests/output

Needs uv, a C++ compiler, mosquitto and libfaketime. On Debian and Ubuntu: apt install g++ mosquitto faketime
The first run downloads ESPHome and Home Assistant into tests/.cache.

Letters such as [D7] refer to docs/requirements.md.
"""

import asyncio
import glob
import json
import os
import re
import shutil
import signal
import socket
import subprocess
import sys
import time
from pathlib import Path

import aiohttp
from aioesphomeapi import APIClient
from PIL import Image, ImageChops

ESPHOME = "2026.12.2"
HOME_ASSISTANT = "2026.12.3"

TESTS = Path(__file__).resolve().parent
CACHE, EXPECTED, OUTPUT = TESTS / ".cache", TESTS / "expected", TESTS / "output"
URL = "http://127.0.0.1:8123"
WARNINGS = "sensor.warning_level"
MORNING = "2026-12-25 09:30:00"  # in UTC. The demo home stands still at 10:30 local time.
LANGUAGE = sys.argv[sys.argv.index("--language") + 1] if "--language" in sys.argv else "de"
problems, accepted = [], set()


def check(what, actual, expected):
    if actual != expected:
        problems.append(f"{what}: {actual!r} instead of {expected!r}")
        print("FAILED ", problems[-1])


# ---------- Programs ----------


def install(name, python, package):
    """Returns a program from a virtual environment of its own. An environment variable such as HASS overrides it."""
    if path := os.environ.get(name.upper()):
        return path
    folder = CACHE / package.replace("==", "-")
    if not (folder / "bin" / name).exists():
        print("Installing", package)
        subprocess.run(["uv", "venv", "-q", "--clear", "--python", python, folder], check=True)
        subprocess.run(["uv", "pip", "install", "-q", "--python", folder / "bin/python", package], check=True)
    return str(folder / "bin" / name)


def start(name, *command, **environment):
    log = open(OUTPUT / f"{name}.log", "w")
    return subprocess.Popen(command, stdout=log, stderr=log, env={**os.environ, **environment})


# ---------- The dashboard ----------


class Device:
    def __init__(self, program):
        self.program, self.process, self.lines, self.screen = program, None, [], None

    async def start(self, seconds=20, **environment):
        """Switches it on or wakes it up. `seconds`: how many milliseconds a second lasts."""
        library = glob.glob("/usr/lib/*/faketime/libfaketimeMT.so.1") + glob.glob("/usr/local/lib/faketime/libfaketimeMT.so.1")
        self.lines = []
        self.process = await asyncio.create_subprocess_exec(
            self.program, stdout=asyncio.subprocess.PIPE, stderr=asyncio.subprocess.STDOUT,
            env={**os.environ, "ESPHOME_SNAPSHOT_DIR": str(OUTPUT), "ESPHOME_PREFDIR": str(OUTPUT / "preferences"),
                 "LD_PRELOAD": library[0], "FAKETIME_TIMESTAMP_FILE": str(OUTPUT / "clock"), "FAKETIME_NO_CACHE": "1",
                 "FAKETIME_DONT_FAKE_MONOTONIC": "1", "TZ": "UTC", "SECOND": str(seconds), **environment})
        asyncio.create_task(self._read(self.process, self.lines))
        self.client = None

    async def _read(self, process, lines):
        while line := await process.stdout.readline():
            lines.append(re.sub(r"\x1b\[[0-9;]*m", "", line.decode()).strip())
            if "Snapshot written to" in lines[-1]:
                self.screen = lines[-1].split()[-1]

    def count(self, text):
        return sum(text in line for line in self.lines)

    async def wait_for(self, text, times=1, timeout=15):
        for _ in range(timeout * 50):
            if self.count(text) >= times:
                return True
            await asyncio.sleep(0.02)
        check(f"waiting for '{text}'", self.lines[-3:], "a new line")
        return False

    async def do(self, action, **data):
        if self.client is None:
            await self.wait_for("setup() finished")
            self.client = APIClient("127.0.0.1", 6053, None, timezone="Europe/Berlin")  # it also answers when asked for the time
            await self.client.connect()
            self.actions = {action.name: action for action in (await self.client.list_entities_services())[1]}
        await self.client.execute_service(self.actions[action], data)

    async def press_without_picture(self, button):
        await self.do("press", which=button, milliseconds=5)
        await asyncio.sleep(0.05)

    async def press(self, *buttons, hold=50):
        """Presses one button after the other, each time waiting for the picture."""
        for button in buttons:
            pictures = self.count("drawn")
            await self.do("press", which=button, milliseconds=hold)
            await self.wait_for("drawn", pictures + 1)

    def picture(self, name):
        """Compares what is on the screen with the expected picture. Like e-paper, the screen keeps it during sleep."""
        picture = Image.open(self.screen).convert("1")
        picture.save(OUTPUT / f"{name}.png", optimize=True)
        if LANGUAGE != "de":
            return
        expected = EXPECTED / f"{name}.png"
        if "--accept" in sys.argv and name not in accepted:  # the same picture can be expected again later
            shutil.copy(OUTPUT / f"{name}.png", expected)
            accepted.add(name)
        if not expected.exists():
            check(f"{name}.png", "new", "in tests/expected")
            return
        difference = ImageChops.difference(picture.convert("L"), Image.open(expected).convert("L"))
        if difference.getbbox():
            difference.save(OUTPUT / f"{name}-difference.png")
        check(f"{name}.png, area that differs", difference.getbbox(), None)

    async def asleep(self):
        """Waits until it has fallen asleep. Returns the pause of the night mode in minutes, 0: the normal interval."""
        await asyncio.wait_for(self.process.wait(), 15)
        await asyncio.sleep(0.05)
        return int(next(line for line in self.lines if "asleep" in line).split()[-1])


def set_clock(utc):
    (OUTPUT / "clock").write_text(utc + "\n")


# ---------- Home Assistant ----------


class HomeAssistant:
    process = session = None

    async def start(self, program):
        folder = OUTPUT / "home"
        shutil.copytree(TESTS / "home", folder)
        subprocess.run([Path(program).with_name("python"), folder / "history.py", folder / "home-assistant_v2.db"], check=True)
        self.process = start("home-assistant", program, "-c", str(folder))
        self.session = aiohttp.ClientSession()
        for _ in range(240):
            try:
                async with self.session.get(URL + "/api/onboarding") as response:
                    if response.status == 200:
                        break
            except aiohttp.ClientError:
                pass
            await asyncio.sleep(0.25)
        user = {"client_id": URL + "/", "name": "Test", "username": "test", "password": "test-home", "language": "de"}
        code = (await self.post("/api/onboarding/users", user))["auth_code"]
        login = {"client_id": URL + "/", "grant_type": "authorization_code", "code": code}
        async with self.session.post(URL + "/auth/token", data=login) as response:
            token = (await response.json())["access_token"]
        self.session.headers["Authorization"] = "Bearer " + token
        while (await self.get("/api/config"))["state"] != "RUNNING":  # until then, it still changes states itself
            await asyncio.sleep(0.1)
        self.socket, self.number, self.calls = await self.session.ws_connect(URL + "/api/websocket", max_msg_size=0), 0, []
        await self.socket.receive_json()
        await self.socket.send_json({"type": "auth", "access_token": token})
        await self.socket.receive_json()
        await self.command("subscribe_events", event_type="call_service")

    async def get(self, path):
        async with self.session.get(URL + path) as response:
            return await response.json()

    async def post(self, path, data):
        async with self.session.post(URL + path, json=data) as response:
            if response.status not in (200, 201):
                raise RuntimeError(f"{path} {data}: {await response.text()}")
            return await response.json()

    async def command(self, type, **data):
        """Sends a command over the websocket. Collects the actions called in the meantime in `calls`."""
        self.number += 1
        await self.socket.send_json({"id": self.number, "type": type, **data})
        while True:
            message = await self.socket.receive_json()
            if message["type"] == "event":
                call = message["event"]["data"]
                self.calls.append(f"{call['domain']}.{call['service']}")
            elif message["id"] == self.number:
                return message.get("result")

    async def forget_calls(self):
        await self.command("ping")
        self.calls.clear()

    async def action(self, name, **data):
        await self.post("/api/services/" + name.replace(".", "/"), data)

    async def state(self, entity, state, **attributes):
        await self.post("/api/states/" + entity, {"state": str(state), "attributes": attributes})

    async def add(self, integration, **data):
        """Adds an integration, with `data` as answers to its questions."""
        step = await self.post("/api/config/config_entries/flow", {"handler": integration})
        while step["type"] in ("form", "menu"):
            answers = {"next_step_id": "broker"}
            if step["type"] == "form":
                fields = {field["name"]: field.get("default") for field in step["data_schema"]}
                answers = {name: data.get(name, default) for name, default in fields.items()}
                answers = {name: answer for name, answer in answers.items() if answer is not None}
            step = await self.post("/api/config/config_entries/flow/" + step["flow_id"], answers)
            if step.get("errors"):
                raise RuntimeError(f"Cannot add {integration}: {step['errors']}")
        return step["result"]["entry_id"]

    async def set_weather(self, condition="rainy", **values):
        weather = {"temperature": 8.7, "humidity": 85, "wind_speed": 19, "pressure": 1023.6, "uv_index": 1}
        await self.state("weather.demo", condition, supported_features=3, **{**weather, **values})

    async def set_room(self, name, temperature, humidity, last_seen="2026-12-25T09:23:00+00:00"):
        for value, state in (("temperature", temperature), ("humidity", humidity), ("last_seen", last_seen)):
            await self.state(f"sensor.{name}_thermometer_{value}", state)

    async def set_warnings(self, *warnings):
        attributes = {"warning_count": len(warnings)}
        for number, (level, name, end) in enumerate(warnings, 1):
            attributes |= {f"warning_{number}_level": level, f"warning_{number}_name": name, f"warning_{number}_end": end}
        await self.state(WARNINGS, max([level for level, _, _ in warnings], default=0), **attributes)

    async def zigbee(self, name, battery=None, low=None, switch=None, online=True):
        """Announces a device the way Zigbee2MQTT does."""
        key = re.sub(r"[^A-Za-z]", "_", name)
        topic = "zigbee2mqtt/" + key
        device = {"device": {"identifiers": [topic], "name": name}, "state_topic": topic, "availability_topic": topic + "/online"}
        entities = {
            "battery": ("sensor", battery, {"device_class": "battery", "unit_of_measurement": "%"}),
            "low": ("binary_sensor", low, {"device_class": "battery", "payload_on": "True", "payload_off": "False"}),
            "switch": ("switch", switch, {"command_topic": topic + "/set"}),
        }
        for value, (platform, state, config) in entities.items():
            if state is not None:
                config |= device | {"unique_id": key + value, "value_template": "{{ value_json." + value + " }}"}
                await self.publish(f"homeassistant/{platform}/{key}/{value}/config", config)
        await self.publish(topic, {"battery": battery, "low": low, "switch": switch})
        await self.publish(topic + "/online", "online" if online else "offline")
        for _ in range(100):  # a new device takes a moment
            states = await self.get("/api/states")
            entities = [state for state in states if state["attributes"].get("friendly_name", "").startswith(name)]
            if entities and all((entity["state"] != "unavailable") == online for entity in entities):
                return
            await asyncio.sleep(0.05)
        check(f"entities of {name}", entities, "available" if online else "unavailable")

    async def publish(self, topic, payload):
        payload = payload if isinstance(payload, str) else json.dumps(payload)
        await self.action("mqtt.publish", topic=topic, payload=payload, retain=True)

    async def allow_actions(self, device, allowed):
        step = await self.post("/api/config/config_entries/options/flow", {"handler": device.entry})
        options = {"allow_service_calls": allowed, "subscribe_logs": False}
        await self.post("/api/config/config_entries/options/flow/" + step["flow_id"], options)

    async def reach(self, device):
        """Connects at once. On its own, it can take some seconds until Home Assistant notices that the device is awake."""
        await self.post(f"/api/config/config_entries/entry/{device.entry}/reload", {})


# ---------- What happens, and what the screen must show ----------


async def first_start(home, device):
    set_clock(MORNING)
    await device.start(USB="1")  # Home Assistant does not know it yet
    await device.wait_for("drawn")
    device.picture("no_connection")  # [F1]

    await home.set_weather()
    await home.set_warnings()
    await home.set_room("aussen", 4.1, 88)
    await home.set_room("kueche", 22.9, 61, "2026-12-25T09:21:10+00:00")
    await home.set_room("bad", 23.4, 68, "2026-12-25T08:12:00+00:00")
    await home.set_room("arbeitszimmer", 18.25, 52, "unknown")  # [D5] 18.3 as in Home Assistant
    await home.set_room("schlafzimmer", 17.9, 55, "2026-12-24T18:30:00+00:00")  # [D6] silent for 15 hours
    device.entry = await home.add("esphome", host="127.0.0.1", port=6053)
    await device.press("green")
    device.picture("actions_not_allowed")  # [F2]

    await home.allow_actions(device, True)
    await device.do("speed", second=1000)


async def pages(home, device):
    """Turns through all pages on USB power. [D1] to [D6], [P1] to [P5], [B1]"""
    await home.add("local_calendar", calendar_name="Familie", **{"import": "create_empty"})
    await home.add("local_todo", todo_list_name="Einkaufsliste")
    await device.press("green")
    device.picture("dashboard_usb")
    await device.press("left")
    device.picture("lists_empty")  # [P4]
    for title, begin, end in (
        ("Besuch 🎄 bei Oma", "2026-12-24", "2026-12-27"),  # [F5] without the emoji
        ("Handwerker für die Heizung im Keller", "2026-12-25 14:15:00", "2026-12-25 15:00:00"),
        ("Papiertonne", "2026-12-26", "2026-12-27"),
        ("Zahnarzt", "2026-12-28 08:15:00", "2026-12-28 09:00:00"),
        ("Zu spät für diese Seite", "2027-01-02 08:00:00", "2027-01-02 09:00:00"),
        ("Schon vorbei", "2026-12-25 08:00:00", "2026-12-25 09:00:00"),
    ):
        kind = "date" if len(begin) == 10 else "date_time"
        times = {"start_" + kind: begin, "end_" + kind: end}
        await home.action("calendar.create_event", entity_id="calendar.familie", summary=title, **times)
    for item in ("Milch", "Brot", "Tomaten", "Kaffee", "Spülmittel", "Batterien CR2032"):
        await home.action("todo.add_item", entity_id="todo.einkaufsliste", item=item)
    await device.press("green", "left")
    device.picture("lists_usb")

    await device.press("right")
    device.picture("dashboard_usb")  # the circle is closed
    await device.press("right")
    device.picture("hours")
    await device.press("right")
    device.picture("days")
    await device.press("right")
    device.picture("room")
    await device.press("right")
    device.picture("room_outside")
    await device.press("right", "right")
    device.picture("room_with_gap")  # [P3]
    await device.press("right")
    device.picture("room_without_history")
    await device.press("right", "right", "right")
    device.picture("dashboard_usb")

    for _ in range(4):  # faster than the screen
        await device.press_without_picture("right")
    await asyncio.sleep(1)
    device.picture("room_outside")
    pictures = device.count("drawn")
    await device.do("late_answer")  # [F4] must be ignored
    await device.wait_for("drawn", pictures + 1)
    device.picture("room_outside")

    pictures = device.count("drawn")
    await device.do("speed", second=10)  # [B2] a minute passes
    await device.wait_for("drawn", pictures + 1)
    device.picture("dashboard_usb")
    await asyncio.sleep(1)
    check("on USB power, awake", device.process.returncode, None)  # [E2]


async def status(home, device):
    """Notes, black bars and the warning sound. [D7] to [D11], [H2]"""
    await device.do("speed", second=1000)
    await home.add("mqtt", broker="127.0.0.1", port=1883, other_settings={"set_client_cert": False, "set_ca_cert": "off"})
    await home.zigbee("Thermometer Küche", battery=8)
    await home.zigbee("Bewegung Flur", battery=64)
    await home.zigbee("Steckdose TV", switch="ON", online=False)
    await home.zigbee("Türsensor Keller", battery=90)
    await home.action("switch.turn_on", entity_id="switch.dashboard_warning_sound")
    await home.set_weather("cloudy")
    await device.do("power", on_usb=False, battery=78)
    await device.press("green")
    device.picture("dashboard")  # both notes

    label = (await home.command("config/label_registry/create", name="reterminal"))["label_id"]
    for entry in await home.command("config/device_registry/list"):
        if entry["name"] in ("Steckdose TV", "Türsensor Keller"):
            await home.command("config/device_registry/update", device_id=entry["id"], labels=[label])
    await home.set_warnings((1, "FROST", "2026-12-25T11:00:00+01:00"))
    await device.press("green")
    device.picture("warning")  # room for one note. The unplugged socket is not offline
    check("sound for frost", device.count("chime"), 0)

    await home.zigbee("Türsensor Keller", battery=90, online=False)
    await home.zigbee("Fenster 🪟 Bad", low=True)
    await home.set_warnings(
        (1, "FROST", "2026-12-25T11:00:00+01:00"),
        (3, "SCHWERES GEWITTER mit HAGEL und STURMBÖEN", "2026-12-26T06:00:00+01:00"),
        (2, "GLÄTTE", None))
    await device.press("green")
    device.picture("two_bars")
    check("sound for severe weather", device.count("chime"), 1)
    await device.press("green")
    check("sound while it lasts", device.count("chime"), 1)

    await home.set_warnings()
    await home.zigbee("Türsensor Keller", battery=90)
    await home.set_weather("rainy")
    await device.press("green")
    device.picture("weak_batteries")  # no ventilation tip while it rains

    set_clock("2026-12-25 22:10:00")
    await home.set_warnings((4, "ORKANBÖEN", "2026-12-26T06:00:00+01:00"))
    await device.press("green")
    check("sound at night", device.count("chime"), 1)
    set_clock(MORNING)
    await home.set_warnings()
    for device_name in ("Thermometer Küche", "Fenster 🪟 Bad"):
        await home.zigbee(device_name, battery=100 if "Küche" in device_name else None, low=False if "Fenster" in device_name else None)


async def variants(home, device):
    """English, extreme values, few rooms, wrong entity IDs. [I4], [D5], [F3]"""
    await home.set_weather("windy-variant", temperature=-12.84, humidity=100, wind_speed=118, pressure=987.5, uv_index=None)
    await home.set_room("aussen", -0.04, 100)
    await home.set_room("kueche", "unavailable", "unavailable", "unavailable")
    await device.press("green")
    device.picture("extreme_values")
    await home.set_weather()
    await home.set_room("aussen", 4.1, 88)
    await home.set_room("kueche", 22.9, 61, "2026-12-25T09:21:10+00:00")

    await device.do("language", german=False)
    await device.press("green")
    device.picture("dashboard_english")
    for name in ("hours", "days", "room"):
        await device.press("right")
        device.picture(name + "_english")
    await device.press("green", "left")
    device.picture("lists_english")
    await device.do("language", german=True)

    await device.do("rooms", count=3)
    await device.press("green")
    device.picture("three_rooms")

    command = "config/entity_registry/update"
    await home.command(command, entity_id="calendar.familie", new_entity_id="calendar.anders")
    await device.press("left")
    device.picture("wrong_calendar")
    await home.command(command, entity_id="calendar.anders", new_entity_id="calendar.familie")


async def battery(home, device):
    """Falling asleep and waking up. [B3], [B4], [E3] to [E6]"""
    await device.press("green")
    pictures = device.count("drawn")
    await device.press("right")
    await device.do("speed", second=10)
    check("pause during the day", await device.asleep(), 0)
    check("pictures: page, then dashboard", device.count("drawn") - pictures, 2)

    await home.forget_calls()
    await device.start(1000)  # woken by the timer
    await home.reach(device)
    check("pause during the day", await device.asleep(), 0)
    device.picture("dashboard_battery")
    await home.command("ping")
    check("questions for the dashboard", sorted(home.calls), ["recorder.get_statistics", "recorder.get_statistics", "weather.get_forecasts"])

    await home.forget_calls()
    await device.start(1000, WOKEN_BY="left")
    await home.reach(device)
    await device.wait_for("drawn")
    device.picture("lists")
    await home.command("ping")
    check("questions for the lists", sorted(home.calls), ["calendar.get_events", "todo.get_items"])
    awake_time = await home.get("/api/states/sensor.dashboard_awake_time")
    check("awake time of the previous wake-up", round(float(awake_time["state"]), 1), 4.2)

    await device.press_without_picture("right")
    await device.do("speed", second=5)
    await device.asleep()
    await device.start(1000, WOKEN_BY="right")
    await device.press_without_picture("right")  # again, before Home Assistant is there
    await home.reach(device)
    await device.wait_for("drawn")
    device.picture("days_battery")

    await device.do("speed", second=100)
    pictures = device.count("drawn")
    await device.do("press", which="green", milliseconds=400)  # four seconds
    await device.wait_for("drawn", pictures + 2)
    device.picture("staying_awake")
    await device.do("speed", second=5)
    await asyncio.sleep(1)
    check("staying awake", device.process.returncode, None)
    pictures = device.count("drawn")
    await device.do("speed", second=100)
    await device.do("press", which="green", milliseconds=400)
    await device.wait_for("drawn", pictures + 2)
    await device.do("speed", second=5)
    check("asleep after holding green again", await device.asleep(), 0)

    # [E4] at night
    set_clock("2026-12-25 22:10:00")
    for room in ("aussen", "kueche", "bad", "arbeitszimmer", "schlafzimmer"):
        await home.set_room(room, 18, 50, "2026-12-25T22:03:00+00:00")
    await device.start(1000)
    await home.reach(device)
    check("pause, hourly", await device.asleep(), 60)
    device.picture("night")
    for option, pause in (("Pause", 350), ("Off", 0)):
        await device.start(1000, USB="1")
        await home.reach(device)
        await device.wait_for("drawn")
        await home.action("select.select_option", entity_id="select.dashboard_night_mode", option=option)
        check("on USB power at night, awake", device.process.returncode, None)
        await device.do("power", on_usb=False, battery=78)  # unplugged, noticed within ten seconds
        check(f"pause, {option}", await device.asleep(), pause)
    set_clock(MORNING)

    # [E5] empty, even without Home Assistant
    await device.start(BATTERY="4")
    check("pause with an empty battery", await device.asleep(), 0)
    device.picture("battery_empty")
    for level, pictures in (("4", 0), ("14", 0)):
        await device.start(BATTERY=level)
        await device.asleep()
        check(f"pictures at {level} %", device.count("drawn"), pictures)
    device.picture("battery_empty")


async def outage(home, device):
    """Home Assistant is gone. [F1]"""
    for room in ("aussen", "kueche", "bad", "arbeitszimmer", "schlafzimmer"):
        await home.set_room(room, 18, 50)
    await device.start(1000, USB="1", BATTERY="16")
    await home.reach(device)
    await device.wait_for("drawn")
    device.picture("before_outage")

    # The connection breaks while the device waits for answers: it keeps the previous ones
    await home.allow_actions(device, False)
    await home.set_room("aussen", 99, 99)
    await device.press_without_picture("green")
    await asyncio.sleep(1)
    await home.command("config_entries/disable", entry_id=device.entry, disabled_by="user")
    await device.wait_for("drawn", 2)
    device.picture("before_outage")

    set_clock("2026-12-25 10:45:00")
    await device.do("speed", second=100)
    await device.press_without_picture("green")  # waits a minute for Home Assistant, here six seconds
    begin = time.monotonic()
    await device.press("right")
    check("turned the page without waiting for that", time.monotonic() - begin < 3, True)
    device.picture("page_during_outage")
    await device.wait_for("drawn", 4)  # a minute later
    device.picture("dashboard_during_outage")  # with the data from 10:30
    pictures = device.count("drawn")
    await device.do("speed", second=20)
    await device.press_without_picture("green")
    await asyncio.sleep(2)
    check("pictures without Home Assistant", device.count("drawn"), pictures)
    await device.do("power", on_usb=False, battery=16)
    await device.asleep()

    for woken_by in ({}, {"WOKEN_BY": "right"}):  # on battery, there is no data after deep sleep
        await device.start(**woken_by)
        await device.asleep()
        check("pictures after waking up without Home Assistant", device.count("drawn"), 0)


async def main():
    signal.signal(signal.SIGTERM, lambda *_: sys.exit("Stopped"))  # also ends the programs below
    for port in (1883, 6053, 8123):
        with socket.socket() as test:
            if test.connect_ex(("127.0.0.1", port)) == 0:
                sys.exit(f"Port {port} is in use, perhaps by an earlier run")
    shutil.rmtree(OUTPUT, ignore_errors=True)
    (OUTPUT / "preferences").mkdir(parents=True)
    EXPECTED.mkdir(exist_ok=True)
    esphome, hass = install("esphome", "3.13", f"esphome=={ESPHOME}"), install("hass", "3.14", f"homeassistant=={HOME_ASSISTANT}")
    print("Building the dashboard for this computer")
    with open(OUTPUT / "build.log", "w") as log:
        if subprocess.run([esphome, "-s", "language", LANGUAGE, "compile", TESTS / "firmware.yaml"], stdout=log, stderr=log).returncode:
            sys.exit((OUTPUT / "build.log").read_text()[-3000:])
    program = next((TESTS / ".esphome").glob("build/dashboard-test/**/program"))

    os.environ["PATH"] += ":/usr/sbin"
    broker = start("mosquitto", "mosquitto", "-p", "1883")  # without a configuration, only for this computer
    home, device = HomeAssistant(), Device(program)
    print("Starting Home Assistant")
    try:
        await home.start(hass)
        for part in (first_start, pages, status, variants, battery, outage):
            print("Testing:", part.__name__.replace("_", " "))
            await part(home, device)
    finally:
        for process in (device.process, home.process, broker):
            if process and process.returncode is None:
                process.terminate()
        if home.session:
            await home.session.close()
    print(f"\n{len(problems)} problems" if problems else "\nEverything is as expected")
    for problem in problems:
        print(" ", problem)
    sys.exit(bool(problems))


if __name__ == "__main__":
    asyncio.run(main())
