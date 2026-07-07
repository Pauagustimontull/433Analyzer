/**
 * @file UnknownManchester.cpp
 * @brief Automatic Manchester signal inference decoder.
 */

#include "UnknownManchester.h"
#include <cstring>

void UnknownManchesterDecoder::reset() {
    _bits.clear();
    _valid = false; _bitCount = 0; _signature = 0;
    _possibleId = 0; _possibleTemp = -999; _possibleHum = -1;
    _crcOk = false; _crcMethod = 0;
}

bool UnknownManchesterDecoder::tryCRC(const uint8_t* data, size_t len) {
    if (len < 2) return false;
    uint8_t crc = CRC::crc8(data, len - 1, 0x31, 0x00);
    if (crc == data[len - 1]) { _crcMethod = 1; return true; }
    crc = CRC::crc8(data, len - 1, 0x07, 0x00);
    if (crc == data[len - 1]) { _crcMethod = 1; return true; }
    uint8_t x = CRC::xor_bytes(data, len - 1);
    if (x == data[len - 1]) { _crcMethod = 2; return true; }
    uint8_t s = CRC::sum_bytes(data, len - 1);
    if (s == data[len - 1]) { _crcMethod = 3; return true; }
    return false;
}

void UnknownManchesterDecoder::inferFields() {
    _possibleId = (_bitCount >= 8) ? (uint8_t)_bits.getBits(0, 8) : 0;
    _possibleTemp = -999;
    _possibleHum  = -1;

    for (size_t off = 8; off + 12 <= _bitCount; off++) {
        int16_t val = (int16_t)_bits.getBits(off, 12);
        if (val & 0x800) val |= 0xF000;
        float t = val / 10.0f;
        if (t > -40.0f && t < 65.0f) { _possibleTemp = val; break; }
        t = (val - 400) / 10.0f;
        if (t > -40.0f && t < 65.0f) { _possibleTemp = val - 400; break; }
    }

    for (size_t off = 16; off + 8 <= _bitCount; off++) {
        uint8_t v = (uint8_t)_bits.getBits(off, 8);
        if (v >= 10 && v <= 99) { _possibleHum = v; break; }
    }
}

bool UnknownManchesterDecoder::detect(const AnalysisResult& frame) {
    return (frame.cluster.encoding == EncodingType::MANCHESTER);
}

bool UnknownManchesterDecoder::decode(const AnalysisResult& frame) {
    reset();

    _signature = 5381;
    _signature = _signature * 33 + frame.cluster.shortPulse / 10;
    _signature = _signature * 33 + frame.cluster.bitsPerFrame;

    _bitCount = Manchester::decode(
        frame.durations, frame.levels,
        frame.count, frame.cluster.shortPulse, 0.35f, _bits
    );

    if (_bitCount < 16) {
        // Try differential Manchester
        _bitCount = Manchester::decodeDifferential(
            frame.durations, frame.levels,
            frame.count, frame.cluster.shortPulse, 0.35f, _bits
        );
    }

    if (_bitCount < 16) return false;

    _crcOk = tryCRC(_bits.data(), _bits.byteCount());
    inferFields();

    _valid = true;
    return true;
}

size_t UnknownManchesterDecoder::toJSON(char* buf, size_t bufLen) const {
    if (!_valid) return 0;
    char hex[130];
    _bits.toHex(hex, sizeof(hex));

    size_t n = snprintf(buf, bufLen,
        "{\"time\":\"%lu\","
        "\"model\":\"Unknown-Manchester\","
        "\"id\":%u,"
        "\"bits\":%u,"
        "\"signature\":\"0x%08X\"",
        (unsigned long)(millis() / 1000),
        _possibleId, (unsigned)_bitCount, _signature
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

void UnknownManchesterDecoder::print() const {
    if (!_valid) return;
    char hex[64];
    _bits.toHex(hex, sizeof(hex));

    Serial.println(F("\n┌─────────────────────────────────────┐"));
    Serial.println(F("│     UNKNOWN MANCHESTER SIGNAL       │"));
    Serial.println(F("├─────────────────────────────────────┤"));
    Serial.printf( "│ Bits:       %u\n", (unsigned)_bitCount);
    Serial.printf( "│ ID (guess): 0x%02X\n", _possibleId);
    Serial.printf( "│ CRC:        %s\n", _crcOk ? "OK ✓" : "Unknown");
    if (_possibleTemp != -999)
        Serial.printf("│ Temp?:      %.1f °C\n", _possibleTemp / 10.0f);
    if (_possibleHum >= 0)
        Serial.printf("│ Hum?:       %d %%\n", _possibleHum);
    Serial.printf( "│ Raw:        %s\n", hex);
    Serial.println(F("└─────────────────────────────────────┘"));
}
