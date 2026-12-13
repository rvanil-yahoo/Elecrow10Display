#pragma once

#include <Arduino.h>

namespace odf {

constexpr const char* kPhotoDirectory = "/photos";
constexpr uint8_t kSdMmcClockPin = 43;
constexpr uint8_t kSdMmcCommandPin = 44;
constexpr uint8_t kSdMmcData0Pin = 39;
constexpr int kSdMmcFrequencyKhz = 10000;
constexpr bool kSdFormatIfEmpty = false;
constexpr uint32_t kSlideDurationMs = 10UL * 1000UL;
constexpr uint32_t kDoubleTapMinMs = 80UL;
constexpr uint32_t kDoubleTapMaxMs = 450UL;
constexpr uint16_t kDoubleTapMaxDistance = 100;
constexpr bool kEnableDisplayOutput = true;
constexpr int kBacklightBrightnessPercent = 50;

}  // namespace odf
