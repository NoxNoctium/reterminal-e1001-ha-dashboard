// Appointments of the next seven days next to the open items of a list. Either one alone fills the page.
#pragma once

#include "canvas.h"

namespace dashboard {

inline void draw_list_title(int x, int x_right, const char *icon, const std::string &title) {
  text(x + 14, 76, icon_small, TextAlign::CENTER, icon);
  text(x + 38, 76, font_title, TextAlign::CENTER_LEFT, fit(title, font_title, x_right - x - 38));
}

inline void draw_no_answer(int x) {
  text(x, 130, font_text, TextAlign::CENTER_LEFT, tr("No answer.", "Keine Antwort."));
  text(x, 160, font_small, TextAlign::CENTER_LEFT, tr("Check the entity ID", "Bitte den Entitätsnamen prüfen"));
}

inline void draw_more(int x, int y, int count) {
  if (count > 0) text(x, y, font_small, TextAlign::CENTER_LEFT, str_sprintf(tr("and %d more", "und %d weitere"), count));
}

inline void draw_events(int x_right) {
  draw_list_title(LEFT, x_right, ICON_CALENDAR, tr("Appointments", "Termine"));
  if (!events) return draw_no_answer(LEFT);
  if (events->empty()) {
    text(LEFT, 130, font_text, TextAlign::CENTER_LEFT, tr("Nothing in the next 7 days", "Nichts in den nächsten 7 Tagen"));
    return;
  }

  const int64_t today = local_time();
  int y = 102, last_day = -1;
  size_t shown = 0;
  for (const Event &event : *events) {
    const int day = std::max(0, days_between(today, event.start));  // it may have begun earlier
    const bool new_day = day != last_day, is_last = shown + 1 == events->size();
    if (y + (new_day ? 66 : 30) > (is_last ? 476 : 450)) break;  // leaves room for "and 3 more"
    if (new_day) {
      dotted_row(LEFT, x_right, y);
      const tm date = time_fields(today + day * 86400);
      text(LEFT, y + 19, font_bold_small, TextAlign::CENTER_LEFT,
           day == 0 ? tr("Today", "Heute") : day == 1 ? tr("Tomorrow", "Morgen") : weekday(date.tm_wday));
      text(x_right, y + 19, font_small, TextAlign::CENTER_RIGHT, str_sprintf("%d.%d.", date.tm_mday, date.tm_mon + 1));
      y += 34;
      last_day = day;
    }
    const tm start = time_fields(event.start);
    const bool all_day = event.all_day || days_between(today, event.start) < 0;
    text(LEFT, y + 13, font_small, TextAlign::CENTER_LEFT,
         all_day ? tr("all day", "ganztags") : clock_time(start.tm_hour, start.tm_min));
    text(LEFT + 90, y + 13, font_bold, TextAlign::CENTER_LEFT, fit(event.title, font_bold, x_right - LEFT - 90));
    y += 32;
    shown++;
  }
  draw_more(LEFT, y + 12, events->size() - shown);
}

inline void draw_todo(int x) {
  draw_list_title(x, RIGHT, ICON_LIST, todo ? todo->name : tr("List", "Liste"));
  if (!todo) return draw_no_answer(x);
  if (todo->count == 0) {
    text(x, 130, font_text, TextAlign::CENTER_LEFT, tr("Nothing on the list", "Nichts auf der Liste"));
    return;
  }

  const int shown = std::min<int>(todo->items.size(), todo->count > 9 ? 8 : 9);
  for (int i = 0; i < shown; i++) {
    const int y = 102 + i * 41;
    dotted_row(x, RIGHT, y);
    screen->rectangle(x + 2, y + 11, 20, 20, BLACK);
    screen->rectangle(x + 3, y + 12, 18, 18, BLACK);
    text(x + 36, y + 21, font_text, TextAlign::CENTER_LEFT, fit(todo->items[i], font_text, RIGHT - x - 36));
  }
  draw_more(x, 102 + shown * 41 + 18, todo->count - shown);
}

inline void draw_lists() {
  if (settings.calendar) draw_events(settings.todo ? 434 : RIGHT);
  if (settings.calendar && settings.todo) screen->filled_rectangle(449, 56, 1, 412, BLACK);
  if (settings.todo) draw_todo(settings.calendar ? 464 : LEFT);
}

}  // namespace dashboard
