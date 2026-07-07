/**
 * @file FineOffset.cpp
 * @brief Fine Offset WH2 / WH5 decoder implementation.
 */

#include "FineOffset.h"
#include <cmath>

void FineOffsetDecoder::reset() {
    _id = 0; _tempC = 0; _humidity = 0;
    _battery = false; _channel = 0; _valid = false;
    _bits.clear();
}

int FineOffsetDecoder::findSync(const uint16_t* d, size_t count) const {
    for (size_t i = 0; i + 1 < count; i += 2) {
        if (match(d[i], MARK, TOL) && match(d[i + 1], SYNC_GAP, 0.40f)) {
            return (int)(i + 2);   // data starts after sync
        }
    }
    return -1;
}

bool FineOffsetDecoder::detect(const AnalysisResult& frame) {
    if (frame.cluster.encoding != EncodingType::PULSE_DISTANCE &&
        frame.cluster.encoding != EncodingType::PWM) return false;

    // Check for a short mark around 500 µs
    if (!match(frame.cluster.shortPulse, MARK, 0.40f)) return false;

    // Check for sync pulse
    return findSync(frame.durations, frame.count) >= 0;
}

bool FineOffsetDecoder::decode(const AnalysisResult& frame) {
    reset();

    int start = findSync(frame.durations, frame.count);
    if (start < 0) return false;

    // Decode pulse-distance bits from start
    size_t nbits = decodePulseDistance(
        frame.durations + start, frame.count - start,
        MARK, SHORT_GAP, LONG_GAP, TOL, _bits
    );

    if (nbits < 40) return false;

    // Verify CRC-8 (poly 0x31) over first 4 bytes, byte 5 = CRC
    uint8_t crc = CRC::crc8(_bits.data(), 4, 0x31, 0x00);
    if (crc != _bits.getByte(4)) return false;

    // Extract fields
    // Byte 0: preamble (0xFF)
    // Byte 1: [7:4]=device type/channel, [3:0]=ID high
    // Byte 2: ID low
    // Byte 3: [7]=battery, [6:4]=temp high, [3:0]+byte4[7:4]=temp low
    _channel  = (_bits.getBits(8, 4));
    _id       = (_bits.getBits(12, 8));
    _battery  = _bits.getBit(20);

    int16_t rawTemp = (int16_t)_bits.getBits(21, 11);
    // Signed: if bit 10 is set, it's negative
    if (rawTemp & 0x400) rawTemp |= 0xF800;   // sign-extend
    _tempC = (rawTemp - 400) / 10.0f;

    _humidity = (uint8_t)_bits.getBits(32, 8);

    _valid = true;
    return true;
}

size_t FineOffsetDecoder::toJSON(char* buf, size_t bufLen) const {
    if (!_valid) return 0;
    char hex[20];
    _bits.toHex(hex, sizeof(hex));

    return snprintf(buf, bufLen,
        "{\"time\":\"%lu\","
        "\"model\":\"Fine Offset WH2\","
        "\"id\":%u,"
        "\"channel\":%u,"
        "\"battery_ok\":%s,"
        "\"temperature_C\":%.1f,"
        "\"humidity\":%u,"
        "\"mic\":\"CRC\","
        "\"raw\":\"%s\"}",
        (unsigned long)(millis() / 1000),
        _id, _channel,
        _battery ? "true" : "false",
        _tempC, _humidity, hex
    );
}

void FineOffsetDecoder::print() const {
    if (!_valid) return;
    Serial.printf("[Fine Offset WH2] ID:%u CH:%u T:%.1f°C H:%u%% Batt:%s\n",
                  _id, _channel, _tempC, _humidity,
                  _battery ? "OK" : "LOW");
}
