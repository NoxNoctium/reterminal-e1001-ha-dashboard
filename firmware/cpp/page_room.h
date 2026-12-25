// Temperature history of one room: 24 hours and 7 days side by side
#pragma once

#include "canvas.h"

namespace dashboard {

inline void draw_chart(int x_left, int x_right, const std::vector<Point> &all_points, int range_days) {
  const time_t end = now().timestamp;
  const int range = range_days * 1440;
  text(x_left, 108, font_bold, TextAlign::CENTER_LEFT, range_days == 1 ? tr("24 hours", "24 Stunden") : tr("7 days", "7 Tage"));

  struct ChartPoint {
    int minutes_ago;
    float temperature;
  };
  std::vector<ChartPoint> points;
  for (const Point &point : all_points) {
    const int minutes_ago = (end - point.time) / 60;
    if (minutes_ago <= range) points.push_back({minutes_ago, point.temperature});
  }
  if (points.size() < 2) {
    text((x_left + x_right) / 2, 280, font_text, TextAlign::CENTER, tr("No history available", "Kein Verlauf vorhanden"));
    return;
  }

  auto colder = [](const ChartPoint &a, const ChartPoint &b) { return a.temperature < b.temperature; };
  const auto lowest = std::min_element(points.begin(), points.end(), colder);
  const auto highest = std::max_element(points.begin(), points.end(), colder);
  auto label = [&](const char *name, const ChartPoint &point) {
    const ESPTime time = ESPTime::from_epoch_local(end - point.minutes_ago * 60);
    return std::string(name) + number(point.temperature, 1) + "°  " +
           (range_days == 1 ? "" : weekday_short(time.day_of_week - 1) + " ") + clock_time(time.hour, time.minute);
  };
  text(x_left, 136, font_small, TextAlign::CENTER_LEFT, label("min ", *lowest));
  text(x_right, 136, font_small, TextAlign::CENTER_RIGHT, label("max ", *highest));

  // Vertical axis: the smallest step that needs at most seven lines
  float step = 0;
  for (float candidate : {0.5f, 1.0f, 2.0f, 5.0f, 10.0f, 20.0f}) {
    step = candidate;
    if (ceilf(highest->temperature / step) - floorf(lowest->temperature / step) <= 6) break;
  }
  const float bottom_value = floorf(lowest->temperature / step) * step;
  const float top_value = std::max(ceilf(highest->temperature / step) * step, bottom_value + 2 * step);
  const int x0 = x_left + 50, y0 = 436, height = 266;
  auto to_x = [&](int minutes_ago) { return x_right - (int) ((long) minutes_ago * (x_right - x0) / range); };
  auto to_y = [&](float value) { return y0 - (int) lroundf((value - bottom_value) / (top_value - bottom_value) * height); };
  for (float value = bottom_value; value < top_value + step / 2; value += step) {
    dotted_row(x0, x_right, to_y(value));
    text(x0 - 8, to_y(value), font_small, TextAlign::CENTER_RIGHT, number(value, step < 1 ? 1 : 0) + "°");
  }

  // Horizontal axis: every six hours, or every midnight with the day's name in between
  const int spacing = range_days == 1 ? 360 : 1440, first = (now().hour * 60 + now().minute) % spacing;
  for (int minutes_ago = first; minutes_ago <= range + spacing; minutes_ago += spacing) {
    if (minutes_ago <= range) screen->filled_rectangle(to_x(minutes_ago), y0, 1, 6, BLACK);
    const ESPTime time = ESPTime::from_epoch_local(end - minutes_ago * 60);
    if (range_days == 1 && minutes_ago <= range) {
      text(std::min(to_x(minutes_ago), x_right - 24), y0 + 20, font_small, TextAlign::CENTER, clock_time(time.hour, 0));
    } else if (range_days == 7 && minutes_ago >= 720 && minutes_ago - 720 <= range) {
      text(std::min(to_x(minutes_ago - 720), x_right - 12), y0 + 20, font_small, TextAlign::CENTER,
           weekday_short(time.day_of_week - 1));
    }
  }

  // The curve, interrupted where the sensor was silent
  for (size_t i = 1; i < points.size(); i++) {
    if (points[i - 1].minutes_ago - points[i].minutes_ago > (range_days == 1 ? 30 : 180)) continue;
    const int xa = to_x(points[i - 1].minutes_ago), ya = to_y(points[i - 1].temperature);
    const int xb = to_x(points[i].minutes_ago), yb = to_y(points[i].temperature);
    const bool steep = abs(yb - ya) > abs(xb - xa);
    for (int d = -1; d <= 1; d++) {
      if (steep) screen->line(xa + d, ya, xb + d, yb, BLACK);
      else screen->line(xa, ya + d, xb, yb + d, BLACK);
    }
  }
  screen->filled_circle(to_x(points.back().minutes_ago), to_y(points.back().temperature), 5, BLACK);
}

inline void draw_room(const Room &room) {
  text(LEFT, 72, font_title, TextAlign::CENTER_LEFT, room.name);
  text(RIGHT, 72, font_title, TextAlign::CENTER_RIGHT,
       number(room.temperature, 1) + "°   " + number(room.humidity, 0) + " %");
  draw_chart(LEFT, 388, history_day, 1);
  draw_chart(412, RIGHT, history_week, 7);
}

}  // namespace dashboard
