// Forecast: five days for the dashboard, ten days on their own page
#pragma once

#include "canvas.h"

namespace dashboard {

inline void draw_five_days() {
  if (!days || days->empty()) return draw_missing_forecast(LEFT + 210, 310);
  const int64_t today = local_time();
  for (int i = 0; i < std::min<int>(days->size(), 5); i++) {
    const Day &day = (*days)[i];
    const int column = 84, x = LEFT + column * i + column / 2;
    text(x, 262, font_bold, TextAlign::CENTER,
         days_between(today, day.date) == 0 ? tr("today") : weekday_short(time_fields(day.date).tm_wday));
    text(x, 312, icon_medium, TextAlign::CENTER, condition(day.condition).icon);
    text(x - 2, 364, font_bold, TextAlign::CENTER_RIGHT, number(day.high, 0) + "°");
    text(x + 3, 364, font_small, TextAlign::CENTER_LEFT, number(day.low, 0) + "°");
    if (day.precipitation > 0) text(x, 390, font_small, TextAlign::CENTER, number(day.precipitation, 1) + " mm");
  }
}

inline void draw_ten_days() {
  if (!days || days->empty()) return draw_missing_forecast(CENTER, 250);
  const int64_t today = local_time();
  for (int i = 0; i < std::min<int>(days->size(), 10); i++) {
    const Day &day = (*days)[i];
    const tm date = time_fields(day.date);
    const int column = (RIGHT - LEFT) / 5, x = LEFT + column * (i % 5) + column / 2, y = 54 + 212 * (i / 5);
    text(x, y + 18, font_title, TextAlign::CENTER,
         days_between(today, day.date) == 0
             ? tr("today")
             : tr("weekday_and_day", {{"weekday", weekday_short(date.tm_wday)}, {"day", to_string(date.tm_mday)}}));
    text(x, y + 82, icon_day, TextAlign::CENTER, condition(day.condition).icon);
    text(x - 5, y + 148, font_title, TextAlign::CENTER_RIGHT, number(day.high, 0) + "°");
    text(x + 5, y + 148, font_text, TextAlign::CENTER_LEFT, number(day.low, 0) + "°");
    std::string details = day.precipitation > 0 ? number(day.precipitation, 1) + " mm" : "";
    if (day.uv >= 0.5f) details += (details.empty() ? "UV " : "  UV ") + number(day.uv, 0);
    text(x, y + 176, font_small, TextAlign::CENTER, details);
  }
  if (days->size() > 5) dotted_row(LEFT, RIGHT, 262);
}

}  // namespace dashboard
