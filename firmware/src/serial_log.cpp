#include "serial_log.h"

#include <stdarg.h>

void logAt(uint32_t ms, const char* tag, const char* format, ...) {
  // 한 줄을 다 만든 다음 한 번에 내보냈다. 조각조각 찍으면 다른 줄이 중간에 끼어들 수 있다
  char line[200];
  int n = snprintf(line, sizeof(line), "[%7lu] %s ", (unsigned long)ms, tag);
  va_list args;
  va_start(args, format);
  vsnprintf(line + n, sizeof(line) - n, format, args);
  va_end(args);
  Serial.println(line);
}

String hexText(const uint8_t* data, size_t len) {
  String out;
  out.reserve(len * 3);
  char two[4];
  for (size_t i = 0; i < len; i++) {
    snprintf(two, sizeof(two), i == 0 ? "%02X" : " %02X", data[i]);
    out += two;
  }
  return out;
}
