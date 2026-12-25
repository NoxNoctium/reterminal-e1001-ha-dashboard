// Calculations that need neither the screen nor Home Assistant. tests/logic.cpp checks them on any computer.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

namespace dashboard {

// ---------- Time ----------
// Home Assistant sends local times such as "2026-12-25T10:30". Here they are the seconds since 1970 on that clock.
// The time zone does not matter, because they are only compared with each other.

// Accepts a date with or without a time. 0: not a date
inline int64_t parse_time(const char *text) {
  int year, month, day, hour = 0, minute = 0, second = 0;
  if (sscanf(text, "%4d-%2d-%2dT%2d:%2d:%2d", &year, &month, &day, &hour, &minute, &second) < 3) return 0;
  // Days since 1970: https://howardhinnant.github.io/date_algorithms.html#days_from_civil
  if (month <= 2) year--;
  const int era = year / 400, year_of_era = year % 400;
  const int day_of_year = (153 * (month > 2 ? month - 3 : month + 9) + 2) / 5 + day - 1;
  const int day_of_era = year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
  return (era * 146097LL + day_of_era - 719468) * 86400 + hour * 3600 + minute * 60 + second;
}

// Hour, minute, day, weekday (0: Sunday) and so on
inline tm time_fields(int64_t time) {
  const time_t seconds = time;
  tm fields;
  gmtime_r(&seconds, &fields);
  return fields;
}

inline int days_between(int64_t from, int64_t to) { return to / 86400 - from / 86400; }

// ---------- Night mode ----------

enum class NightMode { OFF, HOURLY, PAUSE };  // in the order of the options in home_assistant.yaml

inline bool is_night(int hour, int from, int until) { return (hour - from + 24) % 24 < (until - from + 24) % 24; }

// Minutes until the next refresh, 0: the normal interval. It also applies to the last half hour of the night.
inline int night_pause(NightMode mode, int hour, int minute, int from, int until) {
  const int rest = (until - hour + 24) % 24 * 60 - minute;  // of the night
  if (mode == NightMode::OFF || !is_night(hour, from, until) || rest < 30) return 0;
  return mode == NightMode::PAUSE ? rest : std::min(rest, 60);
}

// ---------- Moon ----------

// Angle between moon and sun in degrees, 0: new, 180: full. Main terms from Meeus, Astronomical Algorithms, ch. 48.
inline double moon_angle(time_t utc) {
  const double t = (utc - 946728000.0) / 86400 / 36525, rad = M_PI / 180;  // centuries since the year 2000
  const double d = 297.8501921 + 445267.1114034 * t, sun = (357.5291092 + 35999.0502909 * t) * rad;
  const double moon = (134.9633964 + 477198.8675055 * t) * rad, d2 = fmod(2 * d, 360) * rad;
  const double angle = d + 6.289 * sin(moon) - 2.1 * sin(sun) + 1.274 * sin(d2 - moon) + 0.658 * sin(d2) +
                       0.214 * sin(2 * moon) + 0.11 * sin(d2 / 2);
  return angle - 360 * floor(angle / 360);
}

enum class Moon { NEW, WAXING, FULL, WANING };

// Full and new moon last about one day before and after the exact time.
inline Moon moon_phase(double angle) {
  if (fabs(angle - 180) < 12) return Moon::FULL;
  if (angle < 12 || angle > 360 - 12) return Moon::NEW;
  return angle < 180 ? Moon::WAXING : Moon::WANING;
}

// ---------- Air ----------

inline float dew_point(float temperature, float humidity) {  // Magnus formula
  const float x = logf(humidity / 100) + 17.62f * temperature / (243.12f + temperature);
  return 243.12f * x / (17.62f - x);
}

enum class Airing { USELESS, DRIES, COOLS };

// What outside air does to a room. The dew point tells how much water the air really holds.
inline Airing airing(float temperature, float humidity, float outside_temperature, float outside_humidity) {
  const float drier = dew_point(temperature, humidity) - dew_point(outside_temperature, outside_humidity);
  const float cooler = temperature - outside_temperature;  // both are NaN if a value is missing, so nothing applies
  if (humidity >= 60 && drier >= 3 && cooler >= 0) return Airing::DRIES;
  if (temperature >= 25 && drier >= 0 && cooler >= 2) return Airing::COOLS;
  return Airing::USELESS;
}

// ---------- Numbers and lists ----------

// "21.5", "--" without a value. 21.25 becomes 21.3 as in Home Assistant; printf alone would make it 21.2. The tiny factor
// is for halves that arrive as 0.14999999.
inline std::string format_number(float value, int decimals, char separator) {
  if (std::isnan(value)) return "--";
  const float scale = powf(10, decimals);
  char text[24];
  snprintf(text, sizeof(text), "%.*f", decimals, roundf(value * scale * 1.000001f) / scale);
  std::string result = text;
  if (result.find_first_of("123456789") == std::string::npos && result[0] == '-') result.erase(0, 1);  // "-0.0"
  std::replace(result.begin(), result.end(), '.', separator);
  return result;
}

// "30min" as in the settings becomes "30 min"
inline std::string with_space(const std::string &interval) {
  const size_t unit = interval.find_first_not_of("0123456789.");
  if (unit == std::string::npos || unit == 0 || interval[unit] == ' ') return interval;
  return interval.substr(0, unit) + " " + interval.substr(unit);
}

// Replaces {name} by its value. Goes through the text once, so that braces in a value stay.
template<typename Values> std::string fill_in(const std::string &text, const Values &values) {
  std::string result;
  for (size_t i = 0; i < text.size();) {
    const auto value = std::find_if(values.begin(), values.end(), [&](const auto &v) {
      return text.compare(i, strlen(v.first) + 2, "{" + std::string(v.first) + "}") == 0;
    });
    if (value == values.end()) {
      result += text[i++];
    } else {
      result += value->second;
      i += strlen(value->first) + 2;
    }
  }
  return result;
}

struct Battery {
  std::string name;
  int level;  // percent, -1: the device only reports that it is low
};

// Weakest first. A device that reports both a level and a low battery appears once, with its level.
inline std::vector<Battery> sort_batteries(const std::vector<Battery> &batteries) {
  std::vector<Battery> result;
  for (const auto &battery : batteries) {
    auto same = std::find_if(result.begin(), result.end(), [&](const Battery &b) { return b.name == battery.name; });
    if (same == result.end()) result.push_back(battery);
    else same->level = std::max(same->level, battery.level);
  }
  std::stable_sort(result.begin(), result.end(), [](const Battery &a, const Battery &b) { return a.level < b.level; });
  return result;
}

}  // namespace dashboard
