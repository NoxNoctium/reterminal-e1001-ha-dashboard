// The dashboard: weather and forecast on the left, rooms on the right, notes and black bars at the bottom
#pragma once

#include "page_days.h"

namespace dashboard {

// ---------- Weather now ----------

inline void draw_weather_now() {
  const Condition &current = condition(weather.condition);
  const std::string temperature = number(weather.temperature, 1) + "°", name = tr(current.en, current.de);
  text(LEFT + 60, 112, icon_huge, TextAlign::CENTER, current.icon);
  text(LEFT + 132, 96, text_width(temperature, font_huge) > 184 ? font_value : font_huge, TextAlign::CENTER_LEFT, temperature);
  text(LEFT + 134, 152, text_width(name, font_title) > 184 ? font_bold_small : font_title, TextAlign::CENTER_LEFT, name);

  auto field = [](int x, const char *label, const std::string &value) {
    text(x, 188, font_small, TextAlign::CENTER_LEFT, label);
    text(x, 212, font_bold, TextAlign::CENTER_LEFT, value);
  };
  field(LEFT, tr("Humidity", "Feuchte"), number(weather.humidity, 0) + " %");
  field(116, "Wind", number(weather.wind, 0) + " km/h");
  field(220, tr("Pressure", "Luftdruck"), number(weather.pressure, 0) + " hPa");
  field(346, tr("UV index", "UV-Index"), number(weather.uv, 0));
  dotted_row(LEFT, 436, 236);
}

// A night sky with the moon as it looks tonight
inline void draw_moon() {
  const int moon_x = 388, moon_y = 109, radius = 24;
  rounded_box(336, 54, 104, 112, 14);
  static const int STARS[][2] = {{349, 92}, {355, 124}, {426, 88}, {421, 128}, {346, 108}, {431, 109}};
  static const int LARGE_STARS[][2] = {{352, 78}, {424, 72}, {428, 120}};
  for (const auto &[x, y] : STARS) screen->draw_pixel_at(x, y, WHITE);
  for (const auto &[x, y] : LARGE_STARS) {
    screen->filled_rectangle(x - 2, y, 5, 1, WHITE);
    screen->filled_rectangle(x, y - 2, 1, 5, WHITE);
  }

  // x, y and radius, seen from the center of the moon
  static const int SEAS[][3] = {{-8, -9, 7}, {-12, 2, 6}, {4, -8, 5}, {9, -2, 5}, {15, -8, 3}, {-6, 11, 4}};
  static const int CRATERS[][3] = {{3, 17, 3}, {11, 11, 2}, {1, 6, 2}, {-14, 14, 2}, {18, 3, 2}, {-1, -18, 2}};
  auto is_dark = [](int x, int y) {
    auto distance = [&](const int *spot) { return (x - spot[0]) * (x - spot[0]) + (y - spot[1]) * (y - spot[1]); };
    for (const auto &sea : SEAS)
      if (distance(sea) <= sea[2] * sea[2] && (x + y) % 2 == 0) return true;  // every other pixel looks grey
    for (const auto &crater : CRATERS)
      if (abs(distance(crater) - crater[2] * crater[2]) <= crater[2] / 2) return true;
    return false;
  };
  const double angle = moon_angle(now().timestamp);
  screen->circle(moon_x, moon_y, radius, WHITE);
  for (int y = -radius; y <= radius; y++) {  // lit from the right while waxing, as seen from the north
    const float half = sqrtf(radius * radius - y * y), edge = half * cosf(angle * M_PI / 180);
    const int from = lroundf(angle < 180 ? edge : -half), to = lroundf(angle < 180 ? half : -edge);
    for (int x = from; x <= to; x++)
      if (!is_dark(x, y)) screen->draw_pixel_at(moon_x + x, moon_y + y, WHITE);
  }

  const Moon phase = moon_phase(angle);
  text(moon_x, 69, font_tiny, TextAlign::CENTER, tr("Moon", "Mond"), WHITE);
  text(moon_x, 149, font_tiny, TextAlign::CENTER,
       phase == Moon::FULL     ? tr("full", "voll")
       : phase == Moon::NEW    ? tr("new", "neu")
       : phase == Moon::WAXING ? tr("waxing", "zunehmend")
                               : tr("waning", "abnehmend"),
       WHITE);
}

// ---------- Black bars: weather warning, offline devices ----------

inline std::string join(const std::vector<std::string> &words) {
  std::string result;
  for (const auto &word : words) result += (result.empty() ? "" : ", ") + word;
  return result;
}

inline std::vector<std::string> black_bars() {
  std::vector<std::string> bars;
  if (status && !status->warnings.empty()) {
    const Warning &worst = status->warnings[0];
    std::string bar = worst.name;
    if (worst.end != 0) {
      const tm end = time_fields(worst.end);
      bar += tr(" until ", " bis ");
      if (days_between(local_time(), worst.end) != 0) bar += weekday_short(end.tm_wday) + " ";
      bar += clock_time(end.tm_hour, end.tm_min) + tr("", " Uhr");
    }
    if (status->warnings.size() > 1)
      bar += str_sprintf(tr(" (+%d more)", " (+%d weitere)"), (int) status->warnings.size() - 1);
    bars.push_back(bar);
  }
  if (status && !status->offline.empty()) {
    const int count = status->offline.size();
    bars.push_back((count == 1 ? tr("1 device offline: ", "1 Gerät offline: ")
                               : str_sprintf(tr("%d devices offline: ", "%d Geräte offline: "), count)) +
                   join(status->offline));
  }
  return bars;
}

inline void draw_bars(const std::vector<std::string> &bars) {
  for (size_t i = 0; i < bars.size(); i++) {
    const int y = 438 - 34 * (bars.size() - 1 - i);
    screen->filled_rectangle(LEFT, y, RIGHT - LEFT, 32, BLACK);
    text(LEFT + 20, y + 16, icon_small, TextAlign::CENTER, ICON_ALERT, WHITE);
    text(LEFT + 42, y + 16, font_small, TextAlign::CENTER_LEFT, fit(bars[i], font_small, RIGHT - LEFT - 52), WHITE);
  }
}

// ---------- Notes at the bottom left: ventilation tip, weak batteries ----------

struct Note {
  const char *icon;
  std::string title, details;
};

inline std::optional<Note> ventilation_note() {
  const auto outside = std::find_if(rooms.begin(), rooms.end(), [](const Room &room) { return room.outdoor; });
  if (!id(ventilation_tip).state || outside == rooms.end() || has_failed(*outside)) return {};
  if (condition(weather.condition).wet) return {};

  std::vector<std::string> dried, cooled;
  for (const Room &room : rooms) {
    if (room.outdoor || has_failed(room)) continue;
    const Airing effect = airing(room.temperature, room.humidity, outside->temperature, outside->humidity);
    if (effect == Airing::DRIES) dried.push_back(room.name);
    if (effect == Airing::COOLS) cooled.push_back(room.name);
  }
  if (!dried.empty()) return Note{ICON_WINDOW, tr("Airing recommended", "Lüften empfohlen"), join(dried)};
  if (!cooled.empty()) return Note{ICON_WINDOW, tr("Airing recommended (cools)", "Lüften empfohlen (kühlt)"), join(cooled)};
  return {};
}

inline std::optional<Note> battery_note() {
  if (!status || status->batteries.empty()) return {};
  std::vector<std::string> devices;
  for (const Battery &battery : status->batteries)
    devices.push_back(battery.level < 0 ? battery.name : battery.name + str_sprintf(" %d %%", battery.level));
  return Note{ICON_BATTERY_ALERT,
              devices.size() == 1 ? tr("Weak battery", "Batterie schwach")
                                  : str_sprintf(tr("%d weak batteries", "%d schwache Batterien"), (int) devices.size()),
              join(devices)};
}

// Without a black bar there is room for two notes, next to one bar for one, next to two bars for none.
inline void draw_notes(int bars) {
  std::vector<Note> notes;
  for (const auto &note : {ventilation_note(), battery_note()})
    if (note) notes.push_back(*note);
  if (notes.empty() || bars > 1) return;

  if (bars == 0) dotted_row(LEFT, 436, 412);
  if (bars == 0 && notes.size() == 1) {
    text(LEFT + 22, 444, icon_row, TextAlign::CENTER, notes[0].icon);
    text(LEFT + 56, 433, font_bold, TextAlign::CENTER_LEFT, notes[0].title);
    text(LEFT + 56, 458, font_small, TextAlign::CENTER_LEFT, fit(notes[0].details, font_small, 364));
    return;
  }
  if (bars == 1) notes.resize(1);
  int y = bars == 0 ? 430 : 420;
  for (const Note &note : notes) {
    text(LEFT + 14, y, icon_small, TextAlign::CENTER, note.icon);
    text(LEFT + 36, y, font_small, TextAlign::CENTER_LEFT, fit(note.title + ": " + note.details, font_small, 384));
    y += 29;
  }
}

// ---------- Rooms: up to three large ones, or up to six compact ones ----------

inline std::string age_text(const Room &room) {
  const int minutes = age(room);
  if (minutes < 0) return tr("unknown", "unbekannt");
  if (minutes == 0) return tr("<1 min ago", "vor <1 min");
  if (minutes < 120) return str_sprintf(tr("%d min ago", "vor %d min"), minutes);
  if (minutes < 48 * 60) return str_sprintf(tr("%d h ago", "vor %d h"), minutes / 60);
  return str_sprintf(tr("%d days ago", "vor %d Tagen"), minutes / 1440);
}

inline void draw_large_room(const Room &room, int x, int y) {
  text(x, y + 26, font_title, TextAlign::CENTER_LEFT, room.name);
  text(RIGHT, y + 26, font_small, TextAlign::CENTER_RIGHT, age_text(room));
  if (has_failed(room)) {
    text(x + 34, y + 84, icon_medium, TextAlign::CENTER, ICON_ALERT);
    text(x + 82, y + 84, font_text, TextAlign::CENTER_LEFT, tr("No signal", "Kein Signal"));
  } else {
    text(x, y + 82, font_value, TextAlign::CENTER_LEFT, number(room.temperature, 1) + "°");
    text(RIGHT, y + 84, font_title, TextAlign::CENTER_RIGHT, number(room.humidity, 0) + " %");
  }
}

inline void draw_compact_room(const Room &room, int x, int middle) {
  const bool long_name = text_width(room.name, font_bold) > 162;
  text(x, middle - 12, long_name ? font_bold_small : font_bold, TextAlign::CENTER_LEFT, fit(room.name, font_bold_small, 166));
  text(x, middle + 14, font_small, TextAlign::CENTER_LEFT, age_text(room));
  if (has_failed(room)) {
    text(RIGHT, middle, icon_row, TextAlign::CENTER_RIGHT, ICON_ALERT);
  } else {
    text(RIGHT - 58, middle, font_row, TextAlign::CENTER_RIGHT, number(room.temperature, 1) + "°");
    text(RIGHT, middle, font_small, TextAlign::CENTER_RIGHT, number(room.humidity, 0) + " %");
  }
}

inline void draw_rooms(int bars) {
  const int x = 464, top = 50, bottom = bars == 0 ? 474 : 468 - 36 * bars;
  screen->filled_rectangle(449, 56, 1, bottom - 62, BLACK);
  const int count = std::min<int>(rooms.size(), 6);
  if (rooms.size() > 6) ESP_LOGW("dashboard", "Only the first 6 of %d rooms fit", (int) rooms.size());
  const int height = std::min(140, (bottom - top) / std::max(count, 1));
  for (int i = 0; i < count; i++) {
    const int y = top + i * height;
    if (i > 0) dotted_row(x, RIGHT, y);
    if (count <= 3) draw_large_room(rooms[i], x, y);
    else draw_compact_room(rooms[i], x, y + height / 2);
  }
}

inline void draw_dashboard() {
  const auto bars = black_bars();
  draw_weather_now();
  draw_moon();
  draw_five_days();
  draw_rooms(bars.size());
  draw_notes(bars.size());
  draw_bars(bars);
}

}  // namespace dashboard
