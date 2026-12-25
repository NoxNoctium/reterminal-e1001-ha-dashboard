// Draws the whole picture: the header and the current page, or a notice instead.
#pragma once

#include "cycle.h"
#include "page_dashboard.h"
#include "page_days.h"
#include "page_hours.h"
#include "page_lists.h"
#include "page_room.h"

namespace dashboard {

inline void draw_empty_battery() {
  screen->filled_rectangle(CENTER - 150, 60, 300, 150, BLACK);
  screen->filled_rectangle(CENTER - 138, 72, 276, 126, WHITE);
  screen->filled_rectangle(CENTER + 150, 105, 20, 60, BLACK);
  screen->filled_rectangle(CENTER - 126, 84, 14, 102, BLACK);
  text(CENTER, 278, font_notice, TextAlign::CENTER, tr("Battery empty", "Akku leer"));
  text(CENTER, 354, font_notice_small, TextAlign::CENTER, tr("Please charge", "Bitte aufladen"));
  text(CENTER, 420, font_text, TextAlign::CENTER,
       tr("To update, connect USB and press the green button", "Zum Aktualisieren USB anschließen und grüne Taste drücken"));
}

inline void draw_notice(const char *title, const char *hint) {
  text(CENTER, 130, icon_huge, TextAlign::TOP_CENTER, ICON_ALERT);
  text(CENTER, 290, font_title, TextAlign::TOP_CENTER, title);
  text(CENTER, 334, font_text, TextAlign::TOP_CENTER, hint);
}

inline void draw_no_connection() {
  draw_notice(tr("No connection to Home Assistant", "Keine Verbindung zu Home Assistant"), "");
}

inline void draw_silence() {
  draw_notice(tr("Home Assistant does not answer", "Home Assistant antwortet nicht"),
              tr("Allow actions in the ESPHome options of this device", "In den ESPHome-Optionen dieses Geräts Aktionen erlauben"));
}

// Date, last update, power supply
inline void draw_header() {
  static const char *const EN[] = {"January", "February", "March",     "April",   "May",      "June",
                                   "July",    "August",   "September", "October", "November", "December"};
  static const char *const DE[] = {"Januar", "Februar", "März",      "April",   "Mai",      "Juni",
                                   "Juli",   "August",  "September", "Oktober", "November", "Dezember"};
  const ESPTime time = now();
  text(LEFT, 22, font_title, TextAlign::CENTER_LEFT,
       str_sprintf(tr("%s, %d %s", "%s, %d. %s"), weekday(time.day_of_week - 1), time.day_of_month,
                   tr(EN[time.month - 1], DE[time.month - 1])));

  const ESPTime updated = ESPTime::from_epoch_local(updated_at);
  std::string line = tr("Updated ", "Stand ") + clock_time(updated.hour, updated.minute) + tr("", " Uhr");
  if (on_mains) {
    text(RIGHT, 22, icon_small, TextAlign::CENTER_RIGHT, ICON_PLUG);
    text(RIGHT - 36, 22, font_small, TextAlign::CENTER_RIGHT, line);
  } else {
    const float battery = id(battery_level).state;
    text(RIGHT, 22, font_small, TextAlign::CENTER_RIGHT, number(battery, 0) + " %");
    text(RIGHT - 52, 22, icon_small, TextAlign::CENTER_RIGHT, battery < 15 ? ICON_BATTERY_ALERT : ICON_BATTERY);

    auto in_seconds = [&](int seconds) {
      const ESPTime later = ESPTime::from_epoch_local(time.timestamp + seconds);
      return clock_time(later.hour, later.minute);
    };
    if (awake_until) line += tr(", awake until ", ", wach bis ") + in_seconds((*awake_until - millis() + second - 1) / second);
    else if (night_minutes() > 0) line += tr(", next ", ", nächster ") + in_seconds(night_minutes() * 60);
    else line += std::string(tr(", every ", ", alle ")) + settings.refresh_battery;
    text(RIGHT - 86, 22, font_small, TextAlign::CENTER_RIGHT, line);
  }
  screen->filled_rectangle(LEFT, 44, RIGHT - LEFT, 2, BLACK);
}

inline void draw_screen(display::Display &display) {
  screen = &display;
  screen->fill(WHITE);
  if (id(battery_empty)) return draw_empty_battery();
  if (updated_at == 0) return draw_no_connection();

  draw_header();
  if (asked > 0 && unanswered == asked) draw_silence();
  else if (page == 0) draw_dashboard();  // without a connection, it shows the data from the last refresh
  else if (!connected()) draw_no_connection();
  else if (page == PAGE_HOURS) draw_hours();
  else if (page == PAGE_DAYS) draw_ten_days();
  else if (page < page_lists()) draw_room(rooms[page - PAGE_ROOMS]);
  else draw_lists();
}

}  // namespace dashboard
