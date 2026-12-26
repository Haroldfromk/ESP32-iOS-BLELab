// 시리얼 로그. 한 줄에 사건 하나, 모양은 [  12345] TX radarFrame seq=17 len=5 hex=01 11 5A 2C 01
#pragma once

#include <Arduino.h>

// 태그: BOOT, ADV, CONN, SUB, RX, TX, ERR, SCAN
void logAt(uint32_t ms, const char* tag, const char* format, ...);

// 지금 시각으로 찍는다
#define LOG(tag, ...) logAt(millis(), tag, __VA_ARGS__)

// 바이트를 "01 5A 2C"처럼 바꾼다. nRF Connect 화면, iOS 콘솔과 눈으로 맞대 보려고 같은 모양으로 했다
String hexText(const uint8_t* data, size_t len);
