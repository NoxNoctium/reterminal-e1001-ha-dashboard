// The texts from firmware/translations in the language of the settings.
#pragma once

#include <initializer_list>
#include <map>

#include "logic.h"

namespace dashboard {

inline std::map<std::string, std::string> texts;

// Reads one language as JSON. Texts that are already there are replaced, so English comes first and fills the gaps.
// The third entry of the list `months` becomes "months_2".
inline void load_texts(const std::string &language) {
  json::parse_json(language, [](JsonObject root) {
    for (JsonPair text : root) {
      const std::string key = text.key().c_str();
      if (!text.value().is<JsonArray>()) {
        texts[key] = text.value() | "";
        continue;
      }
      int i = 0;
      for (JsonVariant entry : text.value().as<JsonArray>()) texts[key + "_" + to_string(i++)] = entry | "";
    }
    return true;
  });
}

// tr("today"), or tr("age_hours", {{"count", "3"}}) to replace {count}
inline std::string tr(const std::string &key, std::initializer_list<std::pair<const char *, std::string>> values = {}) {
  const auto found = texts.find(key);
  return found == texts.end() ? key : fill_in(found->second, values);
}

}  // namespace dashboard
