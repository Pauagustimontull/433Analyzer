/**
 * @file Config.h
 * @brief Global configuration constants for rf433-sniffer.
 *
 * All tuneable parameters live here so the rest of the codebase
 * stays free of magic numbers.  Build-flag overrides (platformio.ini)
 * take precedence.
 */
#pragma once

#include <cstdint>
#include <cstddef>

// ── Hardware pins (ESP32 defaults) ──────────────────────────────────
#ifndef RF433_CC1101_CS
#define RF433_CC1101_CS   5
#endif
#ifndef RF433_CC1101_GDO0
#define RF433_CC1101_GDO0 4
#endif
#ifndef RF433_CC1101_GDO2
#define RF433_CC1101_GDO2 2
#endif
#ifndef RF433_CC1101_MOSI
#define RF433_CC1101_MOSI 23
#endif
#ifndef RF433_CC1101_MISO
#define RF433_CC1101_MISO 19
#endif
#ifndef RF433_CC1101_SCK
#define RF433_CC1101_SCK  18
#endif

// ── Pulse capture ───────────────────────────────────────────────────
#ifndef RF433_MAX_PULSES
#define RF433_MAX_PULSES  1024          // Circular buffer depth
#endif
#ifndef RF433_GAP_THRESHOLD
#define RF433_GAP_THRESHOLD 10000       // µs – silence that ends a frame
#endif
#ifndef RF433_MIN_PULSES
#define RF433_MIN_PULSES  20            // Ignore frames shorter than this
#endif

// ── Decoder registry ────────────────────────────────────────────────
#ifndef RF433_MAX_DECODERS
#define RF433_MAX_DECODERS 16
#endif

// ── JSON output ─────────────────────────────────────────────────────
#ifndef RF433_JSON_BUFFER
#define RF433_JSON_BUFFER 1024
#endif

// ── Analyzer ────────────────────────────────────────────────────────
constexpr size_t  HISTOGRAM_BINS       = 64;
constexpr float   CLUSTER_TOLERANCE    = 0.25f;  // 25 % relative width
constexpr float   PWM_RATIO_MIN        = 1.5f;
constexpr float   PWM_RATIO_MAX        = 4.0f;
constexpr float   MANCHESTER_RATIO_MIN = 0.8f;
constexpr float   MANCHESTER_RATIO_MAX = 1.2f;

// ── Frequencies ─────────────────────────────────────────────────────
constexpr float   DEFAULT_FREQ_MHZ     = 433.92f;
