// Drawing helpers for all pages. The screen has 800 x 480 pixels, each black or white.
#pragma once

#include "questions.h"

namespace dashboard {

using display::TextAlign;

inline display::Display *screen;  // while a picture is drawn

const Color &BLACK = Color::BLACK, &WHITE = Color::WHITE;
constexpr int LEFT = 16, RIGHT = 784, CENTER = 400;  // margins and middle of the screen

// Material Design Icons. Each one must also be listed in fonts.yaml.
constexpr const char *ICON_ALERT = "\U000F0026", *ICON_BATTERY = "\U000F0079", *ICON_BATTERY_ALERT = "\U000F0083",
                     *ICON_CALENDAR = "\U000F00ED", *ICON_PLUG = "\U000F06A5", *ICON_LIST = "\U000F0756",
                     *ICON_WINDOW = "\U000F11DC";

// ---------- Words and numbers ----------

inline std::string number(float value, int decimals) { return format_number(value, decimals, tr("decimal_separator")[0]); }

// 0: Sunday, as in time_fields()
inline std::string weekday(int day) { return tr("weekdays_" + to_string(day)); }
inline std::string weekday_short(int day) { return tr("weekdays_short_" + to_string(day)); }

inline std::string clock_time(int hour, int minute) { return str_sprintf("%02d:%02d", hour, minute); }

// ---------- Text and lines ----------

inline void text(int x, int y, font::Font *font, TextAlign align, const std::string &s, Color color = BLACK) {
  screen->print(x, y, font, color, align, s.c_str());
}

inline int text_width(const std::string &s, font::Font *font) {
  int x, y, width, height;
  screen->get_text_bounds(0, 0, s.c_str(), font, TextAlign::TOP_LEFT, &x, &y, &width, &height);
  return width;
}

// Shortens s until it fits, without cutting a UTF-8 character
inline std::string fit(std::string s, font::Font *font, int max_width) {
  if (text_width(s, font) <= max_width) return s;
  while (!s.empty() && text_width(s + "...", font) > max_width) {
    do s.pop_back();
    while (!s.empty() && (s.back() & 0xC0) == 0x80);
  }
  return s + "...";
}

inline void dotted_row(int x1, int x2, int y) {
  for (int x = x1; x < x2; x += 4) screen->draw_pixel_at(x, y, BLACK);
}

inline void rounded_box(int x, int y, int width, int height, int radius) {
  screen->filled_rectangle(x + radius, y, width - 2 * radius, height, BLACK);
  screen->filled_rectangle(x, y + radius, width, height - 2 * radius, BLACK);
  for (int cx : {x + radius, x + width - 1 - radius})
    for (int cy : {y + radius, y + height - 1 - radius}) screen->filled_circle(cx, cy, radius, BLACK);
}

// ---------- Weather ----------

struct Condition {
  const char *key, *icon;
  bool wet;  // no ventilation tip
};

inline const Condition &condition(const std::string &key) {
  static const Condition CONDITIONS[] = {
      {"clear-night", "\U000F0594"},
      {"cloudy", "\U000F0590"},
      {"exceptional", "\U000F0F2F"},
      {"fog", "\U000F0591"},
      {"hail", "\U000F0592", true},
      {"lightning", "\U000F0593", true},
      {"lightning-rainy", "\U000F067E", true},
      {"partlycloudy", "\U000F0595"},
      {"pouring", "\U000F0596", true},
      {"rainy", "\U000F0597", true},
      {"snowy", "\U000F0598", true},
      {"snowy-rainy", "\U000F067F", true},
      {"sunny", "\U000F0599"},
      {"windy", "\U000F059D"},
      {"windy-variant", "\U000F059E"},
  };
  static const Condition UNKNOWN = {"unknown", ICON_ALERT};
  for (const auto &condition : CONDITIONS)
    if (key == condition.key) return condition;
  return UNKNOWN;
}

inline void draw_missing_forecast(int x, int y) {
  text(x, y, font_text, TextAlign::CENTER, tr("no_forecast"));
}

}  // namespace dashboard
