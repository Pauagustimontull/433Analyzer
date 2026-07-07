/**
 * @file UnknownPWM.cpp
 * @brief Automatic PWM signal inference decoder implementation.
 *
 * This is the "learning" decoder – it tries to make sense of any
 * PWM-encoded signal by using heuristics and accumulating knowledge
 * across multiple receptions.
 */

#include "UnknownPWM.h"
#include <cstring>

void UnknownPWMDecoder::reset() {
    _bits.clear();
    _valid = false;
    _signature = 0;
    _bitCount = 0;
    _crcMethod = 0;
    _crcOk = false;
    _possibleTemp = -999;
    _possibleHum = -1;
    _possibleId = 0;
}

uint32_t UnknownPWMDecoder::computeSignature(const AnalysisResult& frame) const {
    // Simple hash from timing parameters + bit count
    uint32_t h = 5381;
    h = h * 33 + frame.cluster.shortPulse / 10;
    h = h * 33 + frame.cluster.longPulse / 10;
    h = h * 33 + frame.cluster.bitsPerFrame;
    return h;
}

bool UnknownPWMDecoder::tryCRC(const uint8_t* data, size_t len) {
    if (len < 2) return false;

    // Try CRC-8 (poly 0x31) over first N-1 bytes, last byte = CRC
    uint8_t crc8 = CRC::crc8(data, len - 1, 0x31, 0x00);
    if (crc8 == data[len - 1]) { _crcMethod = 1; return true; }

    // Try CRC-8 (poly 0x07)
    crc8 = CRC::crc8(data, len - 1, 0x07, 0x00);
    if (crc8 == data[len - 1]) { _crcMethod = 1; return true; }

    // Try XOR checksum
    uint8_t xorSum = CRC::xor_bytes(data, len - 1);
    if (xorSum == data[len - 1]) { _crcMethod = 2; return true; }

    // Try arithmetic sum
    uint8_t sum = CRC::sum_bytes(data, len - 1);
    if (sum == data[len - 1]) { _crcMethod = 3; return true; }

    // Try sum mod 256 with complement
    if ((uint8_t)(~sum + 1) == data[len - 1]) { _crcMethod = 3; return true; }

    return false;
}

void UnknownPWMDecoder::inferFields(const BitStream& bits, size_t nbits) {
    _possibleTemp = -999;
    _possibleHum  = -1;
    _possibleId   = 0;

    // First 8 bits are often an ID or rolling code
    if (nbits >= 8) {
        _possibleId = (uint8_t)bits.getBits(0, 8);
    }

    // Scan for temperature-like fields (search 8-12 bit windows)
    // Expect values in range -400 to +600 (representing -40.0 to +60.0 °C)
    for (size_t offset = 8; offset + 12 <= nbits; offset++) {
        // Try 12-bit signed
        int16_t val12 = (int16_t)bits.getBits(offset, 12);
        if (val12 & 0x800) val12 |= 0xF000;

        // Common encoding: value / 10, sometimes offset by 400 or 500
        float t1 = val12 / 10.0f;
        float t2 = (val12 - 400) / 10.0f;
        float t3 = (val12 - 500) / 10.0f;

        if (t1 > -40.0f && t1 < 65.0f && _possibleTemp == -999) {
            _possibleTemp = val12;
        } else if (t2 > -40.0f && t2 < 65.0f && _possibleTemp == -999) {
            _possibleTemp = val12 - 400;
        } else if (t3 > -40.0f && t3 < 65.0f && _possibleTemp == -999) {
            _possibleTemp = val12 - 500;
        }
    }

    // Scan for humidity-like fields (8-bit values 0-100)
    for (size_t offset = 16; offset + 8 <= nbits; offset++) {
        uint8_t val = (uint8_t)bits.getBits(offset, 8);
        if (val >= 10 && val <= 99 && _possibleHum < 0) {
            _possibleHum = val;
        }
    }
}

void UnknownPWMDecoder::updateLearning(uint32_t sig, size_t nbits) {
    // Find existing entry
    for (size_t i = 0; i < _deviceCount; i++) {
        if (_devices[i].signature == sig) {
            _devices[i].seenCount++;
            return;
        }
    }

    // Create new entry
    if (_deviceCount < MAX_LEARNED) {
        _devices[_deviceCount].signature = sig;
        _devices[_deviceCount].seenCount = 1;
        _devices[_deviceCount].bitLength = (uint8_t)nbits;
        _devices[_deviceCount].crcType   = _crcMethod;
        _deviceCount++;
    }
}

bool UnknownPWMDecoder::detect(const AnalysisResult& frame) {
    return (frame.cluster.encoding == EncodingType::PWM);
}

bool UnknownPWMDecoder::decode(const AnalysisResult& frame) {
    reset();

    _signature = computeSignature(frame);

    size_t nbits = decodePWM(
        frame.durations, frame.count,
        frame.cluster.shortPulse, frame.cluster.longPulse,
        0.35f, _bits
    );

    if (nbits < 16) return false;

    _bitCount = nbits;

    // Try CRC validation
    _crcOk = tryCRC(_bits.data(), _bits.byteCount());

    // Infer possible data fields
    inferFields(_bits, nbits);

    // Update learning database
    updateLearning(_signature, nbits);

    _valid = true;
    return true;
}

size_t UnknownPWMDecoder::toJSON(char* buf, size_t bufLen) const {
    if (!_valid) return 0;

    char hex[130];
    _bits.toHex(hex, sizeof(hex));

    const char* crcName = "unknown";
    switch (_crcMethod) {
        case 1: crcName = "CRC-8"; break;
        case 2: crcName = "XOR"; break;
        case 3: crcName = "SUM"; break;
    }

    size_t n = snprintf(buf, bufLen,
        "{\"time\":\"%lu\","
        "\"model\":\"Unknown-PWM\","
        "\"id\":%u,"
        "\"bits\":%u,"
        "\"mic\":\"%s\","
        "\"mic_ok\":%s,"
        "\"signature\":\"0x%08X\"",
        (unsigned long)(millis() / 1000),
        _possibleId,
        (unsigned)_bitCount,
        crcName,
        _crcOk ? "true" : "false",
        _signature
    );

    if (_possibleTemp != -999) {
        n += snprintf(buf + n, bufLen - n,
            ",\"possible_temperature_C\":%.1f", _possibleTemp / 10.0f);
    }
    if (_possibleHum >= 0) {
        n += snprintf(buf + n, bufLen - n,
            ",\"possible_humidity\":%d", _possibleHum);
    }

    n += snprintf(buf + n, bufLen - n, ",\"raw\":\"%s\"}", hex);
    return n;
}

void UnknownPWMDecoder::print() const {
    if (!_valid) return;

    Serial.println(F("\n┌─────────────────────────────────────┐"));
    Serial.println(F("│       UNKNOWN PWM SIGNAL            │"));
    Serial.println(F("├─────────────────────────────────────┤"));
    Serial.printf( "│ Signature:  0x%08X              │\n", _signature);
    Serial.printf( "│ Bits:       %u                      │\n", (unsigned)_bitCount);
    Serial.printf( "│ ID (guess): 0x%02X                    │\n", _possibleId);

    if (_crcOk) {
        const char* crcName = "???";
        switch (_crcMethod) {
            case 1: crcName = "CRC-8"; break;
            case 2: crcName = "XOR"; break;
            case 3: crcName = "SUM"; break;
        }
        Serial.printf("│ CRC:        %s ✓                 │\n", crcName);
    } else {
        Serial.println(F("│ CRC:        Unknown              │"));
    }

    if (_possibleTemp != -999) {
        Serial.printf("│ Temp?:      %.1f °C                │\n",
                      _possibleTemp / 10.0f);
    }
    if (_possibleHum >= 0) {
        Serial.printf("│ Hum?:       %d %%                   │\n", _possibleHum);
    }

    char hex[64];
    _bits.toHex(hex, sizeof(hex));
    Serial.printf( "│ Raw:        %s\n", hex);
    Serial.println(F("└─────────────────────────────────────┘"));

    // Learning info
    for (size_t i = 0; i < _deviceCount; i++) {
        if (_devices[i].signature == _signature && _devices[i].seenCount > 1) {
            Serial.printf("  → Device seen %u times (learning...)\n",
                          _devices[i].seenCount);
        }
    }
}
