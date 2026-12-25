// Buttons, refreshing and falling asleep. Steps that take time are scripts in cycle.yaml.
#pragma once

#include "questions.h"

namespace dashboard {

inline std::optional<uint32_t> last_button;  // millis(), for one minute
inline bool page_requested;                  // by a button, and not on the screen yet
inline std::optional<uint32_t> awake_until;  // millis() at which staying awake for logs and updates ends
inline bool preparing = true;                // the refresh has not reached Home Assistant yet
inline bool refreshed;                       // at least once since the start

// ---------- Buttons ----------

inline void button_pressed() {
  last_button = millis();
  page_requested = true;
}

inline void turn_page(int step) {
  button_pressed();
  page += step;
  if (!preparing || updated_at != 0) id(show_page).execute();  // while waking up, the refresh shows it
}

inline void press_green() {
  button_pressed();
  page = 0;
  id(refresh).execute();
  id(watch_green).execute();
}

// The header changes. Without data, the last picture stays.
inline void redraw() {
  if (updated_at != 0) id(draw).execute();
}

// Green button held for three seconds
inline void toggle_awake() {
  if (awake_until) awake_until.reset();
  else awake_until = millis() + 30 * 60 * second;
  if (!id(refresh).is_running() && !id(show_page).is_running()) redraw();  // otherwise they draw soon
}

// ---------- Refreshing ----------

// After power-on or deep sleep
inline void start(bool by_button) {
  if (by_button) button_pressed();
  id(watch_green).execute();
  id(refresh).execute();
}

// Refreshes when USB was plugged in or unplugged
inline bool power_changed() {
  const bool before = on_mains;
  id(read_power).execute();
  if (on_mains != before) id(refresh).execute();
  return on_mains != before;
}

// Once empty, the battery must recover to 15 % first. Its voltage rises again as soon as the load is gone.
inline bool battery_ran_out() {
  const int limit = id(battery_empty) ? std::max(15, settings.battery_empty_at) : settings.battery_empty_at;
  return !on_mains && id(battery_level).state <= limit;
}

inline void ask_to_charge() {
  page = 0;
  last_button.reset();
  awake_until.reset();
  if (id(battery_empty)) return;  // the notice is on the screen already
  id(battery_empty) = true;
  id(has_picture) = false;
  id(draw).execute();
}

// Home Assistant is not there. The last picture stays, its header tells how old it is.
inline void keep_picture() {
  if (updated_at != 0) return;  // awake since then, so the data is still there
  page = 0;
  last_button.reset();
  if (!id(has_picture)) id(draw).execute();  // says that the connection is missing
}

// All answers are there, or Home Assistant took too long. Returns whether to draw the page.
inline bool page_ready() {
  if (unanswered > 0)
    ESP_LOGW("dashboard", "No answer from Home Assistant. Allow actions for this device, see README.md");
  if (page_requested) last_button = millis();  // the minute starts when the page is there
  page_requested = false;
  if (connected() && now().is_valid()) {
    updated_at = now().timestamp;
    id(has_picture) = true;
  }
  return updated_at != 0 || !id(has_picture);  // the connection may have been lost right after waking up
}

// ---------- Sleeping ----------

// Minutes until the next refresh at night, 0: the normal interval
inline int night_minutes() {
  const ESPTime time = now();
  if (!time.is_valid()) return 0;
  const auto mode = NightMode(id(night_mode).active_index().value_or(int(NightMode::HOURLY)));
  return night_pause(mode, time.hour, time.minute, settings.night_from, settings.night_until);
}

inline bool busy() {
  return !refreshed || id(refresh).is_running() || id(show_page).is_running() || id(draw).is_running() ||
         id(chime).is_running();
}

// Runs several times a second and decides what to do when nothing else is going on
inline void tick() {
  if (busy()) return;
  if (last_button && millis() - *last_button > 60 * second) {
    last_button.reset();
    if (page != 0) {
      page = 0;
      id(show_page).execute();
      return;
    }
  }
  if (awake_until && int32_t(millis() - *awake_until) >= 0) {
    awake_until.reset();
    redraw();
    return;
  }
  if (!on_mains && !last_button && !awake_until && !power_changed()) id(fall_asleep).execute(night_minutes());
}

}  // namespace dashboard
