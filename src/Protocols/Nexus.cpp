/**
 * @file Nexus.cpp
 * @brief Nexus-TH decoder implementation.
 */

#include "Nexus.h"

void NexusDecoder::reset() {
    _id = 0; _tempC = 0; _humidity = 0;
    _battery = false; _channel = 0; _valid = false;
    _bits.clear();
}

int NexusDecoder::findSync(const uint16_t* d, size_t count) const {
    // Look for at least 3 consecutive sync pulses (mark + ~4000 µs gap)
    int consecutive = 0;
    for (size_t i = 0; i + 1 < count; i += 2) {
        if (match(d[i], MARK, TOL) && match(d[i + 1], SYNC_GAP, 0.35f)) {
            consecutive++;
            if (consecutive >= 3) {
                return (int)(i + 2);
            }
        } else {
            consecutive = 0;
        }
    }
    return -1;
}

bool NexusDecoder::detect(const AnalysisResult& frame) {
    if (frame.cluster.encoding != EncodingType::PULSE_DISTANCE &&
        frame.cluster.encoding != EncodingType::PWM) return false;

    if (!match(frame.cluster.shortPulse, MARK, 0.40f)) return false;

    return findSync(frame.durations, frame.count) >= 0;
}

bool NexusDecoder::decode(const AnalysisResult& frame) {
    reset();

    int start = findSync(frame.durations, frame.count);
    if (start < 0) return false;

    size_t nbits = decodePulseDistance(
        frame.durations + start, frame.count - start,
        MARK, SHORT_GAP, LONG_GAP, TOL, _bits
    );

    if (nbits < 36) return false;

    // Extract fields
    _id      = (uint8_t)_bits.getBits(0, 8);
    _battery = !_bits.getBit(8);          // 0 = OK, 1 = low
    _channel = (uint8_t)_bits.getBits(10, 2) + 1;

    int16_t rawTemp = (int16_t)_bits.getBits(12, 12);
    if (rawTemp & 0x800) rawTemp |= 0xF000;   // sign-extend
    _tempC = rawTemp / 10.0f;

    _humidity = (uint8_t)_bits.getBits(28, 8);

    // Validity check: humidity should be 0-100 or 0xFF (no sensor)
    if (_humidity > 100 && _humidity != 0xFF) return false;

    _valid = true;
    return true;
}

size_t NexusDecoder::toJSON(char* buf, size_t bufLen) const {
    if (!_valid) return 0;
    return snprintf(buf, bufLen,
        "{\"time\":\"%lu\","
        "\"model\":\"Nexus-TH\","
        "\"id\":%u,"
        "\"channel\":%u,"
        "\"battery_ok\":%s,"
        "\"temperature_C\":%.1f,"
        "\"humidity\":%u}",
        (unsigned long)(millis() / 1000),
        _id, _channel,
        _battery ? "true" : "false",
        _tempC, _humidity
    );
}

void NexusDecoder::print() const {
    if (!_valid) return;
    Serial.printf("[Nexus-TH] ID:%u CH:%u T:%.1f°C H:%u%% Batt:%s\n",
                  _id, _channel, _tempC, _humidity,
                  _battery ? "OK" : "LOW");
}
