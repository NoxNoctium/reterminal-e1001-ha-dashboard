// What the dashboard knows: its settings, the rooms, Home Assistant's answers and its own state.
#pragma once

#include <optional>

#include "logic.h"

namespace dashboard {

struct Settings {  // from dashboard.yaml, see settings.yaml
  bool german;
  int stale_after_hours, night_from, night_until, battery_empty_at;
  const char *refresh_battery;  // for the header
  bool calendar, todo;          // configured at all
};
inline Settings settings;

struct Room {  // from room.yaml and room_builtin.yaml, in the order of the screen
  const char *name;
  const char *temperature_id, *humidity_id, *last_seen_id;  // entities in Home Assistant
  bool outdoor;
  float temperature = NAN, humidity = NAN;
  int64_t last_seen = 0;  // in UTC, 0: unknown
};
inline std::vector<Room> rooms;
inline int builtin_room = -1;         // the one that room_builtin.yaml measures itself, -1: none
inline uint32_t builtin_measured_at;  // in millis()

// ---------- Answers from Home Assistant, empty without one ----------

struct Weather {
  std::string condition;
  float temperature = NAN, humidity = NAN, wind = NAN, pressure = NAN, uv = NAN;
};
inline Weather weather;  // now

struct Day {
  std::string condition;
  int64_t date;
  float high, low, precipitation, uv;
};
inline std::optional<std::vector<Day>> days;

struct Hour {
  std::string condition;
  int64_t time;
  float temperature, precipitation;
};
inline std::optional<std::vector<Hour>> hours;

struct Warning {
  std::string name;
  int level;     // 1 to 4
  int64_t end;   // 0: unknown
};
struct Status {
  std::vector<Warning> warnings;
  std::vector<std::string> offline;
  std::vector<Battery> batteries;
};
inline std::optional<Status> status;

struct Point {
  time_t time;
  float temperature;
};
inline std::vector<Point> history_day, history_week;

struct Event {
  std::string title;
  int64_t start;
  bool all_day;
};
inline std::optional<std::vector<Event>> events;

struct TodoList {
  std::string name;
  int count;                       // of all open items
  std::vector<std::string> items;  // as many as fit
};
inline std::optional<TodoList> todo;

// ---------- State of the device ----------

inline uint32_t second = 1000;    // in milliseconds. The tests let time pass faster.
inline bool on_mains;             // USB power
inline time_t updated_at;         // last refresh of the page on the screen, 0: Home Assistant sent nothing yet

// 0: dashboard, 1: next hours, 2: next days, then one page per room, then appointments and list
constexpr int PAGE_HOURS = 1, PAGE_DAYS = 2, PAGE_ROOMS = 3;
inline int page;
inline int page_lists() { return PAGE_ROOMS + rooms.size(); }
inline int page_count() { return page_lists() + (settings.calendar || settings.todo); }

inline ESPTime now() { return id(ha_time).now(); }
inline int64_t local_time() { return parse_time(now().strftime("%Y-%m-%dT%H:%M:%S").c_str()); }
inline bool connected() { return api::global_api_server->is_connected(true); }

inline bool is_builtin(const Room &room) { return builtin_room >= 0 && &room == &rooms[builtin_room]; }

inline void builtin_measured(float temperature, float humidity) {
  if (builtin_room < 0) return;  // the sensor was faster than the list of rooms
  rooms[builtin_room].temperature = temperature;
  rooms[builtin_room].humidity = humidity;
  builtin_measured_at = millis();
}

// Minutes since a thermometer's last message, -1: unknown
inline int age(const Room &room) {
  if (is_builtin(room)) return (millis() - builtin_measured_at) / 60000;
  return room.last_seen == 0 ? -1 : std::max<int64_t>(0, (now().timestamp - room.last_seen) / 60);
}

inline bool has_failed(const Room &room) {
  return std::isnan(room.temperature) || age(room) > settings.stale_after_hours * 60;
}

}  // namespace dashboard
