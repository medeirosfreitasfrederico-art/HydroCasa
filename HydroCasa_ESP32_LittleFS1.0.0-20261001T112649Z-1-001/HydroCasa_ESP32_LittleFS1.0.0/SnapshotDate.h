#pragma once

#include <stddef.h>

inline bool isSnapshotDate(const char* date, size_t length) {
  if (length != 10 || date[4] != '-' || date[7] != '-') return false;
  for (size_t i = 0; i < length; ++i) {
    if (i != 4 && i != 7 && (date[i] < '0' || date[i] > '9')) return false;
  }

  const int year = (date[0] - '0') * 1000 + (date[1] - '0') * 100 +
                   (date[2] - '0') * 10 + (date[3] - '0');
  const int month = (date[5] - '0') * 10 + (date[6] - '0');
  const int day = (date[8] - '0') * 10 + (date[9] - '0');
  if (year == 0 || month < 1 || month > 12 || day < 1) return false;

  constexpr int daysPerMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  const bool leapYear = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
  return day <= daysPerMonth[month - 1] + (month == 2 && leapYear);
}
