/**
 * @file Oregon.cpp
 * @brief Oregon Scientific v2.1 decoder implementation.
 */

#include "Oregon.h"
#include <cstring>

void OregonDecoder::reset() {
    _sensorType = 0; _channel = 0; _rollingCode = 0;
    _tempC = 0; _humidity = 0; _battery = false; _valid = false;
    _sensorName[0] = '\0';
    _bits.clear(); _nibbles.clear();
}

int OregonDecoder::findPreamble(const uint16_t* d, const uint8_t* levels,
                                size_t count) const {
    // Look for a sequence of short pulses (preamble = Manchester 1s)
    int shortRun = 0;
    for (size_t i = 0; i < count; i++) {
        if (match(d[i], SHORT_PULSE, TOL)) {
            shortRun++;
            if (shortRun >= 24) {
                return (int)(i + 1);
            }
        } else if (match(d[i], LONG_PULSE, TOL)) {
            // Long pulse in preamble is OK (2 half-bits)
            shortRun += 2;
            if (shortRun >= 24) {
                return (int)(i + 1);
            }
        } else {
            shortRun = 0;
        }
    }
    return -1;
}

void OregonDecoder::reverseNibbles(const BitStream& src, BitStream& dst,
                                   size_t nbits) {
    dst.clear();
    // Oregon v2.1 sends nibbles LSN first within each byte.
    // We process 4 bits at a time and swap nibble pairs.
    size_t nibbles = nbits / 4;
    for (size_t i = 0; i + 1 < nibbles; i += 2) {
        // Second nibble first (high nibble)
        for (int b = 0; b < 4; b++) {
            dst.addBit(src.getBit((i + 1) * 4 + b));
        }
        // First nibble second (low nibble)
        for (int b = 0; b < 4; b++) {
            dst.addBit(src.getBit(i * 4 + b));
        }
    }
    // If odd nibble count, copy last nibble as-is
    if (nibbles % 2 == 1) {
        size_t last = (nibbles - 1) * 4;
        for (int b = 0; b < 4; b++) {
            dst.addBit(src.getBit(last + b));
        }
    }
}

const char* OregonDecoder::sensorTypeName(uint16_t code) const {
    switch (code) {
        case 0x1D20: return "THGR122N";
        case 0x1D30: return "THGR968";
        case 0xF824: return "THGN132N";
        case 0xF8B4: return "THGR810";
        case 0x1A2D: return "THGR228N";
        case 0xCA2C: return "THGR328N";
        case 0x0A4D: return "THR228N";
        case 0xFA28: return "THGR810a";
        case 0x1A3D: return "THGR918";
        case 0xEA4C: return "TNPH01";
        default:     return "Unknown";
    }
}

bool OregonDecoder::detect(const AnalysisResult& frame) {
    // Oregon v2.1 is Manchester-encoded
    if (frame.cluster.encoding != EncodingType::MANCHESTER) return false;

    // Check timing is around 500 µs short pulse
    if (!match(frame.cluster.shortPulse, SHORT_PULSE, 0.40f)) return false;

    return findPreamble(frame.durations, frame.levels, frame.count) >= 0;
}

bool OregonDecoder::decode(const AnalysisResult& frame) {
    reset();

    int start = findPreamble(frame.durations, frame.levels, frame.count);
    if (start < 0) return false;

    // Manchester-decode from preamble end
    size_t nbits = Manchester::decode(
        frame.durations + start, frame.levels + start,
        frame.count - start, SHORT_PULSE, TOL, _bits
    );

    if (nbits < 32) return false;

    // Reverse nibbles (Oregon v2.1 quirk)
    reverseNibbles(_bits, _nibbles, nbits);

    // Extract sensor type (first 16 bits after nibble reversal)
    _sensorType = (uint16_t)_nibbles.getBits(0, 16);
    strncpy(_sensorName, sensorTypeName(_sensorType), sizeof(_sensorName) - 1);

    // Channel: bits 16-19
    _channel = (uint8_t)_nibbles.getBits(16, 4);

    // Rolling code: bits 20-27
    _rollingCode = (uint8_t)_nibbles.getBits(20, 8);

    // Flags: bits 28-31 (battery in bit 28)
    _battery = !_nibbles.getBit(30);   // 0 = low, 1 = ok

    // Temperature: BCD digits at bits 32-43
    // Three BCD nibbles: tens, units, tenths
    if (nbits >= 44) {
        uint8_t tens   = (uint8_t)_nibbles.getBits(32, 4);
        uint8_t units  = (uint8_t)_nibbles.getBits(36, 4);
        uint8_t tenths = (uint8_t)_nibbles.getBits(40, 4);
        _tempC = tens * 10.0f + units + tenths * 0.1f;

        // Sign nibble: bits 44-47
        if (nbits >= 48) {
            uint8_t sign = (uint8_t)_nibbles.getBits(44, 4);
            if (sign) _tempC = -_tempC;
        }
    }

    // Humidity: BCD digits at bits 48-55
    if (nbits >= 56) {
        uint8_t hTens  = (uint8_t)_nibbles.getBits(48, 4);
        uint8_t hUnits = (uint8_t)_nibbles.getBits(52, 4);
        _humidity = hTens * 10 + hUnits;
    }

    _valid = (_sensorType != 0);
    return _valid;
}

size_t OregonDecoder::toJSON(char* buf, size_t bufLen) const {
    if (!_valid) return 0;
    char hex[40];
    _nibbles.toHex(hex, sizeof(hex));

    return snprintf(buf, bufLen,
        "{\"time\":\"%lu\","
        "\"model\":\"Oregon-v2.1\","
        "\"subtype\":\"%s\","
        "\"id\":%u,"
        "\"channel\":%u,"
        "\"battery_ok\":%s,"
        "\"temperature_C\":%.1f,"
        "\"humidity\":%u,"
        "\"raw\":\"%s\"}",
        (unsigned long)(millis() / 1000),
        _sensorName, _rollingCode, _channel,
        _battery ? "true" : "false",
        _tempC, _humidity, hex
    );
}

void OregonDecoder::print() const {
    if (!_valid) return;
    Serial.printf("[Oregon v2.1 %s] RC:%u CH:%u T:%.1f°C H:%u%% Batt:%s\n",
                  _sensorName, _rollingCode, _channel,
                  _tempC, _humidity, _battery ? "OK" : "LOW");
}
