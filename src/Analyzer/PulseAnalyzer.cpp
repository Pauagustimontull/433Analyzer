/**
 * @file PulseAnalyzer.cpp
 * @brief PulseAnalyzer implementation.
 */

#include "PulseAnalyzer.h"
#include <Arduino.h>

bool PulseAnalyzer::analyse(uint16_t* durations, uint8_t* levels,
                            size_t count, AnalysisResult& result) {
    result.durations = durations;
    result.levels    = levels;
    result.count     = count;
    result.valid     = false;

    if (count < RF433_MIN_PULSES) return false;

    // Build histogram
    result.histogram.build(durations, count);
    if (result.histogram.binCount() < 2) return false;

    // Cluster analysis
    result.cluster = Cluster::analyse(result.histogram, durations, count);
    result.valid = (result.cluster.encoding != EncodingType::UNKNOWN);

    return result.valid;
}

void PulseAnalyzer::printResult(const AnalysisResult& r) {
    Serial.println(F("\n═══════════════════════════════════════"));
    Serial.println(F("        PULSE ANALYSIS RESULT"));
    Serial.println(F("═══════════════════════════════════════"));
    Serial.printf("  Pulses:      %u\n", (unsigned)r.count);
    Serial.printf("  Encoding:    %s\n", Cluster::encodingName(r.cluster.encoding));
    Serial.printf("  Short pulse: %u µs\n", r.cluster.shortPulse);
    Serial.printf("  Long pulse:  %u µs\n", r.cluster.longPulse);
    Serial.printf("  Ratio:       %.2f\n", r.cluster.ratio);
    if (r.cluster.syncPulse > 0) {
        Serial.printf("  Sync pulse:  %u µs\n", r.cluster.syncPulse);
    }
    Serial.printf("  Repeats:     %u\n", (unsigned)r.cluster.repeatCount);
    Serial.printf("  Bits/frame:  ~%u\n", (unsigned)r.cluster.bitsPerFrame);
    Serial.println(F("───────────────────────────────────────"));
    r.histogram.print();
    Serial.println(F("═══════════════════════════════════════\n"));
}
