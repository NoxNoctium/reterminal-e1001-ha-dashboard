// Next 24 hours: temperature above, precipitation below, on a common time axis
#pragma once

#include "canvas.h"

namespace dashboard {

inline void draw_hours() {
  const int count = hours ? hours->size() : 0;
  if (count < 2) return draw_missing_forecast(CENTER, 250);

  float lowest = INFINITY, highest = -INFINITY, total = 0, most = 0;
  int wettest = 0;
  for (int i = 0; i < count; i++) {
    const Hour &hour = (*hours)[i];
    lowest = std::min(lowest, hour.temperature);
    highest = std::max(highest, hour.temperature);
    total += hour.precipitation;
    if (hour.precipitation > most) {
      most = hour.precipitation;
      wettest = i;
    }
  }
  const float middle = (lowest + highest) / 2, range = std::max(highest - lowest, 5.0f);
  auto to_x = [&](int i) { return 48 + i * 704 / 23; };
  auto to_y = [&](float value) { return 254 - (int) lroundf((value - middle) / range * 104); };

  const bool dry = total < 0.1f;

  for (int i = 1; i < count; i++) {
    const tm time = time_fields((*hours)[i].time);
    if (time.tm_hour != 0) continue;  // midnight
    const int x = to_x(i) - 15, bottom = dry ? 336 : 440;
    for (int y = 200; y < bottom; y += 4) screen->draw_pixel_at(x, y, BLACK);
    text(x + 6, bottom + 6, font_small, TextAlign::CENTER_LEFT, weekday(time.tm_wday));
  }
  for (int i = 0; i < count; i += 3) {
    const Hour &hour = (*hours)[i];
    text(to_x(i), 66, font_bold, TextAlign::CENTER, clock_time(time_fields(hour.time).tm_hour, 0));
    text(to_x(i), 114, icon_medium, TextAlign::CENTER, condition(hour.condition).icon);
    text(to_x(i), 166, font_title, TextAlign::CENTER, number(hour.temperature, 0) + "°");
    screen->filled_circle(to_x(i), to_y(hour.temperature), 4, BLACK);
  }
  for (int i = 1; i < count; i++) {
    const int y1 = to_y((*hours)[i - 1].temperature), y2 = to_y((*hours)[i].temperature);
    for (int d = -1; d <= 1; d++) screen->line(to_x(i - 1), y1 + d, to_x(i), y2 + d, BLACK);
  }

  if (dry) {
    text(CENTER, 410, font_text, TextAlign::CENTER,
         tr("No precipitation in the next 24 hours", "Kein Niederschlag in den nächsten 24 Stunden"));
    return;
  }
  text(LEFT, 334, font_small, TextAlign::CENTER_LEFT,
       tr("Precipitation, total ", "Niederschlag, gesamt ") + number(total, 1) + " mm");
  const float scale = 60 / std::max(most, 1.0f);
  for (int i = 0; i < count; i++) {
    const int height = lroundf((*hours)[i].precipitation * scale);
    screen->filled_rectangle(to_x(i) - 11, 432 - height, 22, height, BLACK);
  }
  screen->filled_rectangle(to_x(0) - 15, 432, to_x(23) - to_x(0) + 30, 1, BLACK);
  text(std::max(to_x(wettest), 60), 420 - (int) lroundf(most * scale), font_small, TextAlign::CENTER, number(most, 1));
}

}  // namespace dashboard
