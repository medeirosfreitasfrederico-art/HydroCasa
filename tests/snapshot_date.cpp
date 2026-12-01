#include "../HydroCasa_ESP32_LittleFS1.0.0-20261001T112649Z-1-001/HydroCasa_ESP32_LittleFS1.0.0/SnapshotDate.h"

#include <cassert>
#include <cstring>

int main() {
  const char* valid[] = {"2026-11-30", "2024-02-29", "2000-02-29", "2025-01-01"};
  for (const char* date : valid) assert(isSnapshotDate(date, std::strlen(date)));

  const char* invalid[] = {
      "", "2026-1-01", "2026-01-010", "2026-11-31", "2026-13-01",
      "2026-01-00", "2025-02-29", "1900-02-29", "0000-01-01", "2026/11/30",
  };
  for (const char* date : invalid) assert(!isSnapshotDate(date, std::strlen(date)));
}
