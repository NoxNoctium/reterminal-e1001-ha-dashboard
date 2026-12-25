// Checks firmware/cpp/logic.h. Run with: g++ -std=c++20 -Wall -Wextra -o /tmp/logic tests/logic.cpp && /tmp/logic
#include "../firmware/cpp/logic.h"

#include <iostream>

using namespace dashboard;

static int failures = 0;

template<typename T, typename U> void expect(const char *what, const T &actual, const U &expected) {
  if (actual == expected) return;
  std::cout << "FAILED: " << what << ": " << actual << " instead of " << expected << "\n";
  failures++;
}

static void test_time() {
  expect("1970", parse_time("1970-01-01"), 0);
  expect("date", parse_time("2026-12-25"), 1798156800);
  expect("time", parse_time("2026-12-25T10:30"), 1798156800 + 37800);
  expect("offset is ignored", parse_time("2026-12-25T10:30:15+00:00"), 1798156800 + 37815);
  expect("not a date", parse_time("unknown"), 0);
  expect("empty", parse_time(""), 0);
  // Every day of 30 years, against the C library
  for (int64_t day = 20000; day < 20000 + 30 * 366; day++) {
    const tm date = time_fields(day * 86400);
    char text[16];
    strftime(text, sizeof(text), "%Y-%m-%d", &date);
    expect(text, parse_time(text), day * 86400);
  }
  expect("Friday", time_fields(parse_time("2026-12-25T23:59")).tm_wday, 5);
  expect("just after midnight", days_between(parse_time("2026-12-25T23:59"), parse_time("2026-12-26T00:01")), 1);
  expect("same day", days_between(parse_time("2026-12-25T00:00"), parse_time("2026-12-25T23:59")), 0);
}

static int refreshes_per_day(NightMode mode, int start) {
  int count = 0;
  for (int minute = start; minute < start + 1440; count++) {
    const int pause = night_pause(mode, minute / 60 % 24, minute % 60, 23, 5);
    minute += pause > 0 ? pause : 30;
  }
  return count;
}

static void test_night() {
  expect("22:59", night_pause(NightMode::PAUSE, 22, 59, 23, 5), 0);
  expect("23:00", night_pause(NightMode::PAUSE, 23, 0, 23, 5), 360);
  expect("23:00 hourly", night_pause(NightMode::HOURLY, 23, 0, 23, 5), 60);
  expect("04:10 hourly, not past the end", night_pause(NightMode::HOURLY, 4, 10, 23, 5), 50);
  expect("04:31", night_pause(NightMode::PAUSE, 4, 31, 23, 5), 0);
  expect("05:00", night_pause(NightMode::PAUSE, 5, 0, 23, 5), 0);
  expect("off", night_pause(NightMode::OFF, 2, 0, 23, 5), 0);
  expect("a night within one day", night_pause(NightMode::PAUSE, 1, 0, 0, 6), 300);
  expect("no night at all", is_night(12, 6, 6), false);
  for (int minute = 0; minute < 1440; minute++) {
    for (auto mode : {NightMode::HOURLY, NightMode::PAUSE}) {
      const int pause = night_pause(mode, minute / 60, minute % 60, 23, 5), end = (minute + pause) % 1440;
      expect("only at night", pause > 0 && !is_night(minute / 60, 23, 5), false);
      expect("wakes up at the end of the night at the latest", pause > 0 && end > 300 && end < 1380, false);
    }
  }
  // The numbers in README.md
  expect("refreshes, off", refreshes_per_day(NightMode::OFF, 720), 48);
  expect("refreshes, hourly", refreshes_per_day(NightMode::HOURLY, 720), 42);
  expect("refreshes, pause", refreshes_per_day(NightMode::PAUSE, 720), 37);
}

static double distance(double angle, double expected) {
  const double difference = fabs(angle - expected);
  return std::min(difference, 360 - difference);
}

static void test_moon() {
  // From the US Naval Observatory, in UTC. The moon moves by half a degree per hour.
  expect("new moon", distance(moon_angle(parse_time("2025-01-29T12:36")), 0) < 0.5, true);
  expect("first quarter", distance(moon_angle(parse_time("2025-02-05T08:02")), 90) < 0.5, true);
  expect("full moon", distance(moon_angle(parse_time("2025-02-12T13:53")), 180) < 0.5, true);
  expect("last quarter", distance(moon_angle(parse_time("2025-02-20T17:32")), 270) < 0.5, true);
  expect("full", moon_phase(180) == Moon::FULL, true);
  expect("new", moon_phase(355) == Moon::NEW, true);
  expect("waxing", moon_phase(90) == Moon::WAXING, true);
  expect("waning", moon_phase(200) == Moon::WANING, true);
}

static void test_air() {
  expect("dew point", lroundf(dew_point(20, 50) * 10), 93);
  expect("damp room, cold outside", airing(19, 68, 4, 88) == Airing::DRIES, true);
  expect("dry room", airing(21, 45, 4, 88) == Airing::USELESS, true);
  expect("outside air just as damp", airing(19, 68, 15, 95) == Airing::USELESS, true);
  expect("damp room, but warmer outside", airing(19, 80, 25, 30) == Airing::USELESS, true);
  expect("hot room, cool outside", airing(27, 50, 20, 60) == Airing::COOLS, true);
  expect("hot room, muggy outside", airing(27, 50, 24, 90) == Airing::USELESS, true);
  expect("no humidity", airing(19, NAN, 4, 88) == Airing::USELESS, true);
  expect("no outside value", airing(27, 70, NAN, 88) == Airing::USELESS, true);
}

static void test_numbers() {
  expect("German", format_number(21.5, 1, ','), "21,5");
  expect("rounds like Home Assistant", format_number(21.25, 1, '.'), "21.3");
  expect("an inexact half", format_number(0.14999999f, 1, '.'), "0.2");
  expect("just below a half", format_number(21.249f, 1, '.'), "21.2");
  expect("negative", format_number(-3.25, 1, '.'), "-3.3");
  expect("no minus zero", format_number(-0.04, 1, '.'), "0.0");
  expect("no minus zero", format_number(-0.4, 0, '.'), "0");
  expect("minus a tenth", format_number(-0.1, 1, '.'), "-0.1");
  expect("half", format_number(6.5, 0, '.'), "7");
  expect("large", format_number(1026.4, 0, '.'), "1026");
  expect("no value", format_number(NAN, 1, '.'), "--");
}

static void test_texts() {
  using Values = std::vector<std::pair<const char *, std::string>>;
  expect("any order", fill_in("{b} of {a}, {b}", Values{{"a", "10"}, {"b", "3"}}), "3 of 10, 3");
  expect("braces in a value stay", fill_in("{a}!", Values{{"a", "{b}"}, {"b", "x"}}), "{b}!");
  expect("unknown word", fill_in("{c} {", Values{{"a", "1"}}), "{c} {");
  expect("interval", with_space("30min"), "30 min");
  expect("interval", with_space("1.5 h"), "1.5 h");
}

static void test_batteries() {
  const auto sorted = sort_batteries({{"Door", 12}, {"Window", -1}, {"Kitchen", -1}, {"Kitchen", 8}});
  expect("one entry per device", sorted.size(), 3u);
  expect("without a level first", sorted[0].name, "Window");
  expect("the level counts", sorted[1].name + std::to_string(sorted[1].level), "Kitchen8");
  expect("strongest last", sorted[2].name, "Door");
}

int main() {
  test_time();
  test_night();
  test_moon();
  test_air();
  test_numbers();
  test_texts();
  test_batteries();
  std::cout << (failures == 0 ? "All calculations are correct\n" : "There are failures\n");
  return failures == 0 ? 0 : 1;
}
