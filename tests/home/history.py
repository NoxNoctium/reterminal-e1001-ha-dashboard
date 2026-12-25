"""Creates the demo home's database with nine days of temperatures before 2026-12-25, 10:30. Runs in Home Assistant's Python."""

import datetime
import math
import sys

from homeassistant.components.recorder.db_schema import (
    SCHEMA_VERSION, Base, SchemaChanges, Statistics, StatisticsMeta, StatisticsRuns, StatisticsShortTerm)
from sqlalchemy import create_engine
from sqlalchemy.orm import Session

NOW = 1798191000  # 2026-12-25 10:30 in Berlin
ROOMS = {"wohnzimmer": (21.0, 1.2), "aussen": (4.0, 4.0), "kueche": (21.5, 1.8), "bad": (22.5, 1.1)}  # mean, swing


def temperature(mean, swing, time):
    hours = (time % 86400) / 3600
    return mean + swing * math.sin((hours - 8) / 24 * 2 * math.pi) + 0.2 * math.sin(time / 5000) + 0.1 * math.sin(time / 1300)


engine = create_engine("sqlite:///" + sys.argv[1])
Base.metadata.create_all(engine)
with Session(engine) as session:
    session.add(SchemaChanges(schema_version=SCHEMA_VERSION))
    session.add(StatisticsRuns(start=datetime.datetime.now(datetime.UTC)))  # there is nothing to catch up on
    for number, (room, (mean, swing)) in enumerate(ROOMS.items(), 1):
        session.add(StatisticsMeta(
            id=number, statistic_id=f"sensor.{room}_thermometer_temperature", source="recorder", unit_of_measurement="°C",
            unit_class="temperature", has_mean=True, has_sum=False, mean_type=1))
        session.flush()
        for table, step, days in (StatisticsShortTerm, 300, 2), (Statistics, 3600, 9):
            for time in range((NOW - days * 86400) // step * step, NOW - step, step):
                if room == "bad" and 5 * 3600 < NOW - time < 9 * 3600:
                    continue  # this thermometer was silent for four hours
                value = temperature(mean, swing, time)
                session.add(table(metadata_id=number, start_ts=time, created_ts=time, mean=value, min=value, max=value))
    session.commit()
