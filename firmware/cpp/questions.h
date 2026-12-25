// What the pages ask Home Assistant, and how the answers are read. The questions themselves are in home_assistant.yaml.
#pragma once

#include "data.h"

namespace dashboard {

inline int request;     // number of the latest request, to ignore late answers that belong to another page
inline int asked;       // questions of this request
inline int unanswered;  // the ones without an answer so far

// Asks for everything the current page shows
inline void ask_questions() {
  page = (page % page_count() + page_count()) % page_count();
  request++;
  asked = unanswered = 0;
  if (!connected()) return;  // keeps the previous answers

  auto ask = [](auto &question, auto... parameters) {
    asked++;
    unanswered++;
    question.execute(request, parameters...);
  };
  if (page == 0) {
    ask(id(ask_weather));
    ask(id(ask_rooms));
    ask(id(ask_status));
  } else if (page == PAGE_HOURS) {
    ask(id(ask_hours));
  } else if (page == PAGE_DAYS) {
    ask(id(ask_weather));
  } else if (page < page_lists()) {
    history_day.clear();  // of another room
    history_week.clear();
    ask(id(ask_rooms));
    ask(id(ask_history), 1);
    ask(id(ask_history), 7);
  } else {
    if (settings.calendar) ask(id(ask_events));
    if (settings.todo) ask(id(ask_todo));
  }
}

// Whether an answer belongs to the current request
inline bool answered(int number) {
  if (number != request) return false;
  unanswered--;
  return true;
}

// Whether the previous answer must go. If only the connection broke, it stays.
inline bool failed(int number, const char *question, const std::string &error) {
  ESP_LOGW("dashboard", "%s failed: %s", question, error.c_str());
  return answered(number) && connected();
}

// ---------- Reading the answers, which replace the previous ones ----------

// Leaves out characters the fonts do not have, such as emojis
inline std::string read_text(JsonVariantConst value) {
  std::string result;
  size_t length;
  for (const char *text = value | ""; *text != 0; text += length) {
    const uint32_t character = unicode::extract_unicode_codepoint(text, &length);
    if (length == 0) break;  // not UTF-8
    if (id(font_small).find_glyph(character) == nullptr) continue;
    if (character == ' ' && (result.empty() || result.back() == ' ')) continue;
    result.append(text, length);
  }
  if (!result.empty() && result.back() == ' ') result.pop_back();
  return result;
}

inline void read_weather(JsonVariantConst answer) {
  const JsonObjectConst current = answer["now"];
  weather = {current["condition"] | "", current["temperature"] | NAN, current["humidity"] | NAN, current["wind"] | NAN,
             current["pressure"] | NAN, current["uv"] | NAN};
  const int64_t today = local_time();
  days.emplace();
  for (JsonObjectConst day : answer["days"].as<JsonArrayConst>()) {
    const int64_t date = parse_time(day["date"] | "");
    if (days_between(today, date) < 0) continue;  // shortly after midnight, the forecast can still start yesterday
    days->push_back({day["condition"] | "", date, day["high"], day["low"], day["precipitation"], day["uv"] | NAN});
  }
}

// Asks for the states of all thermometers: {{ [[states('sensor.kitchen_temperature'), ...], ...] }}
inline std::string rooms_template() {
  std::string list;
  for (const Room &room : rooms)
    if (!is_builtin(room))
      list += str_sprintf("[states('%s'), states('%s'), states('%s')], ", room.temperature_id, room.humidity_id, room.last_seen_id);
  return "{{ [" + list + "] }}";
}

inline void forget_rooms() {
  for (Room &room : rooms)
    if (!is_builtin(room)) room.temperature = room.humidity = NAN, room.last_seen = 0;
}

inline void read_rooms(JsonVariantConst answer) {
  size_t i = 0;
  for (Room &room : rooms) {
    if (is_builtin(room)) continue;
    const JsonVariantConst states = answer[i++];
    room.temperature = parse_number<float>(states[0] | "").value_or(NAN);  // "unavailable" is not a number
    room.humidity = parse_number<float>(states[1] | "").value_or(NAN);
    room.last_seen = parse_time(states[2] | "");
  }
}

inline void read_hours(JsonVariantConst answer) {
  hours.emplace();
  for (JsonObjectConst hour : answer.as<JsonArrayConst>())
    hours->push_back({hour["condition"] | "", parse_time(hour["time"] | ""), hour["temperature"], hour["precipitation"]});
}

inline void read_status(JsonVariantConst answer) {
  status.emplace();
  for (JsonObjectConst warning : answer["warnings"].as<JsonArrayConst>())
    status->warnings.push_back({read_text(warning["name"]), warning["level"], parse_time(warning["end"] | "")});
  std::stable_sort(status->warnings.begin(), status->warnings.end(),
                   [](const Warning &a, const Warning &b) { return a.level > b.level; });
  for (JsonVariantConst name : answer["offline"].as<JsonArrayConst>()) status->offline.push_back(read_text(name));
  for (JsonObjectConst battery : answer["batteries"].as<JsonArrayConst>())
    status->batteries.push_back({read_text(battery["name"]), battery["level"] | -1});
  status->batteries = sort_batteries(status->batteries);

  // The sound comes once when severe weather is announced, and never at night
  const bool severe = !status->warnings.empty() && status->warnings[0].level >= 3;
  if (severe && !id(severe_warning) && id(warning_sound).state &&
      !is_night(now().hour, settings.night_from, settings.night_until))
    id(chime).execute();
  id(severe_warning) = severe;
}

inline void read_history(JsonVariantConst answer, int range) {
  auto &points = range == 1 ? history_day : history_week;
  for (JsonArrayConst point : answer.as<JsonArrayConst>()) points.push_back({point[0].as<uint32_t>(), point[1]});
}

inline void read_events(JsonVariantConst answer) {
  events.emplace();
  for (JsonObjectConst event : answer.as<JsonArrayConst>()) {
    const char *start = event["start"] | "";
    events->push_back({read_text(event["title"]), parse_time(start), strchr(start, 'T') == nullptr});
  }
}

inline void read_todo(JsonVariantConst answer) {
  todo.emplace(TodoList{read_text(answer["name"]), answer["count"], {}});
  for (JsonVariantConst item : answer["items"].as<JsonArrayConst>()) todo->items.push_back(read_text(item));
}

}  // namespace dashboard
