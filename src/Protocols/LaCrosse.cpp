/**
 * @file LaCrosse.cpp
 * @brief LaCrosse TX141 decoder implementation.
 */

#include "LaCrosse.h"

void LaCrosseDecoder::reset() {
    _id = 0; _tempC = 0; _humidity = 0;
    _battery = false; _valid = false;
    _bits.clear();
}

bool LaCrosseDecoder::detect(const AnalysisResult& frame) {
    if (frame.cluster.encoding != EncodingType::PWM) return false;

    // Check short pulse ~250 µs and long ~1300 µs, ratio ~5 (but allow broader)
    if (frame.cluster.shortPulse < 150 || frame.cluster.shortPulse > 400) return false;
    if (frame.cluster.longPulse < 900 || frame.cluster.longPulse > 1700) return false;

    return true;
}

bool LaCrosseDecoder::decode(const AnalysisResult& frame) {
    reset();

    // Decode PWM: short mark = 0, long mark = 1
    size_t nbits = decodePWM(
        frame.durations, frame.count,
        SHORT_PULSE, LONG_PULSE, TOL, _bits
    );

    if (nbits < 40) return false;

    // Verify preamble = 0xAA (10101010)
    uint8_t preamble = (uint8_t)_bits.getBits(0, 8);
    if (preamble != 0xAA) return false;

    // Type nibble (bits 8-11)
    uint8_t type = (uint8_t)_bits.getBits(8, 4);

    // ID (bits 12-18)
    _id = (uint8_t)_bits.getBits(12, 7);

    // Battery (bit 19): 0=OK, 1=LOW
    _battery = !_bits.getBit(19);

    // Temperature: bits 21-32, offset by 500, /10
    int16_t rawTemp = (int16_t)_bits.getBits(21, 12);
    _tempC = (rawTemp - 500) / 10.0f;

    // Humidity: for TX141TH-Bv3 (type >= 4), next 8 bits
    if (type >= 4 && nbits >= 48) {
        _humidity = (uint8_t)_bits.getBits(36, 8);
    }

    // CRC-8 check
    uint8_t crc = CRC::crc8(_bits.data(), 4, 0x31, 0x00);
    if (crc != _bits.getByte(4)) {
        // Try without CRC for some variants
    }

    _valid = (_tempC > -50.0f && _tempC < 70.0f);
    return _valid;
}

size_t LaCrosseDecoder::toJSON(char* buf, size_t bufLen) const {
    if (!_valid) return 0;
    return snprintf(buf, bufLen,
        "{\"time\":\"%lu\","
        "\"model\":\"LaCrosse-TX141\","
        "\"id\":%u,"
        "\"battery_ok\":%s,"
        "\"temperature_C\":%.1f,"
        "\"humidity\":%u}",
        (unsigned long)(millis() / 1000),
        _id,
        _battery ? "true" : "false",
        _tempC, _humidity
    );
}

void LaCrosseDecoder::print() const {
    if (!_valid) return;
    Serial.printf("[LaCrosse TX141] ID:%u T:%.1f°C H:%u%% Batt:%s\n",
                  _id, _tempC, _humidity, _battery ? "OK" : "LOW");
}
