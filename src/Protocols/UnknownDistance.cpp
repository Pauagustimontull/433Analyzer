/**
 * @file UnknownDistance.cpp
 * @brief Automatic Pulse Distance signal inference decoder.
 */

#include "UnknownDistance.h"
#include <cstring>

void UnknownDistanceDecoder::reset() {
    _bits.clear(); _valid = false; _bitCount = 0; _signature = 0;
    _possibleId = 0; _possibleTemp = -999; _possibleHum = -1;
    _crcOk = false; _crcMethod = 0;
}

bool UnknownDistanceDecoder::tryCRC(const uint8_t* data, size_t len) {
    if (len < 2) return false;
    uint8_t c = CRC::crc8(data, len-1, 0x31, 0x00);
    if (c == data[len-1]) { _crcMethod=1; return true; }
    c = CRC::crc8(data, len-1, 0x07, 0x00);
    if (c == data[len-1]) { _crcMethod=1; return true; }
    uint8_t x = CRC::xor_bytes(data, len-1);
    if (x == data[len-1]) { _crcMethod=2; return true; }
    uint8_t s = CRC::sum_bytes(data, len-1);
    if (s == data[len-1]) { _crcMethod=3; return true; }
    return false;
}

void UnknownDistanceDecoder::inferFields() {
    _possibleId = (_bitCount >= 8) ? (uint8_t)_bits.getBits(0, 8) : 0;
    _possibleTemp = -999; _possibleHum = -1;
    for (size_t o = 8; o+12 <= _bitCount; o++) {
        int16_t v = (int16_t)_bits.getBits(o, 12);
        if (v & 0x800) v |= 0xF000;
        float t = v / 10.0f;
        if (t > -40 && t < 65) { _possibleTemp = v; break; }
        t = (v-400)/10.0f;
        if (t > -40 && t < 65) { _possibleTemp = v-400; break; }
    }
    for (size_t o = 16; o+8 <= _bitCount; o++) {
        uint8_t v = (uint8_t)_bits.getBits(o, 8);
        if (v >= 10 && v <= 99) { _possibleHum = v; break; }
    }
}

bool UnknownDistanceDecoder::detect(const AnalysisResult& frame) {
    return (frame.cluster.encoding == EncodingType::PULSE_DISTANCE);
}

bool UnknownDistanceDecoder::decode(const AnalysisResult& frame) {
    reset();
    _signature = 5381;
    _signature = _signature*33 + frame.cluster.shortPulse/10;
    _signature = _signature*33 + frame.cluster.longPulse/10;
    _signature = _signature*33 + frame.cluster.bitsPerFrame;

    uint16_t mark = frame.cluster.shortPulse;
    uint16_t sGap = frame.cluster.shortPulse;
    uint16_t lGap = frame.cluster.longPulse;

    _bitCount = decodePulseDistance(
        frame.durations, frame.count,
        mark, sGap, lGap, 0.35f, _bits
    );
    if (_bitCount < 16) return false;

    _crcOk = tryCRC(_bits.data(), _bits.byteCount());
    inferFields();
    _valid = true;
    return true;
}

size_t UnknownDistanceDecoder::toJSON(char* buf, size_t bufLen) const {
    if (!_valid) return 0;
    char hex[130]; _bits.toHex(hex, sizeof(hex));
    size_t n = snprintf(buf, bufLen,
        "{\"time\":\"%lu\",\"model\":\"Unknown-PD\","
        "\"id\":%u,\"bits\":%u,\"signature\":\"0x%08X\"",
        (unsigned long)(millis()/1000), _possibleId,
        (unsigned)_bitCount, _signature);
    if (_possibleTemp != -999)
        n += snprintf(buf+n, bufLen-n, ",\"possible_temperature_C\":%.1f",
                      _possibleTemp/10.0f);
    if (_possibleHum >= 0)
        n += snprintf(buf+n, bufLen-n, ",\"possible_humidity\":%d", _possibleHum);
    n += snprintf(buf+n, bufLen-n, ",\"raw\":\"%s\"}", hex);
    return n;
}

void UnknownDistanceDecoder::print() const {
    if (!_valid) return;
    char hex[64]; _bits.toHex(hex, sizeof(hex));
    Serial.println(F("\n┌─────────────────────────────────────┐"));
    Serial.println(F("│   UNKNOWN PULSE DISTANCE SIGNAL     │"));
    Serial.printf( "│ Bits: %u  ID: 0x%02X  CRC: %s\n",
                   (unsigned)_bitCount, _possibleId, _crcOk?"OK ✓":"?");
    if (_possibleTemp != -999)
        Serial.printf("│ Temp?: %.1f°C\n", _possibleTemp/10.0f);
    Serial.printf( "│ Raw: %s\n", hex);
    Serial.println(F("└─────────────────────────────────────┘"));
}
