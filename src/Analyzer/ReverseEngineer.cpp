/**
 * @file ReverseEngineer.cpp
 * @brief Reverse-engineering engine implementation.
 */

#include "ReverseEngineer.h"
#include <Arduino.h>
#include <cstring>
#include <cmath>

// ── Common CRC polynomials to brute-force ───────────────────────────
struct CRCPoly {
    uint8_t     poly;
    uint8_t     init;
    const char* name;
};

static const CRCPoly kPolys[] = {
    { 0x31, 0x00, "CRC-8/0x31"    },
    { 0x31, 0xFF, "CRC-8/0x31/FF" },
    { 0x07, 0x00, "CRC-8/0x07"    },
    { 0x07, 0xFF, "CRC-8/0x07/FF" },
    { 0x8C, 0x00, "CRC-8/Dallas"  },
    { 0x9B, 0x00, "CRC-8/0x9B"    },
    { 0x39, 0x00, "CRC-8/0x39"    },
    { 0x13, 0x00, "CRC-8/Rohc"    },
};
static constexpr size_t kPolyCount = sizeof(kPolys) / sizeof(kPolys[0]);

// ═════════════════════════════════════════════════════════════════════
//  DISCOVER MODE
// ═════════════════════════════════════════════════════════════════════

CRCMatch ReverseEngineer::bruteForceCRC(const BitStream& bits, size_t byteCount) {
    CRCMatch m;
    if (byteCount < 2) return m;

    // Try each polynomial with the CRC in the last byte
    for (size_t p = 0; p < kPolyCount; p++) {
        uint8_t crc = CRC::crc8(bits.data(), byteCount - 1,
                                kPolys[p].poly, kPolys[p].init);
        if (crc == bits.getByte(byteCount - 1)) {
            m.found     = true;
            m.polyIndex = (uint8_t)p;
            m.dataStart = 0;
            m.dataLen   = (uint8_t)(byteCount - 1);
            m.crcOffset = (uint8_t)(byteCount - 1);
            m.initVal   = kPolys[p].init;
            m.name      = kPolys[p].name;
            return m;
        }
    }

    // Try XOR checksum
    uint8_t x = CRC::xor_bytes(bits.data(), byteCount - 1);
    if (x == bits.getByte(byteCount - 1)) {
        m.found = true; m.name = "XOR";
        m.dataLen = (uint8_t)(byteCount - 1);
        m.crcOffset = (uint8_t)(byteCount - 1);
        return m;
    }

    // Try arithmetic sum
    uint8_t s = CRC::sum_bytes(bits.data(), byteCount - 1);
    if (s == bits.getByte(byteCount - 1)) {
        m.found = true; m.name = "SUM";
        m.dataLen = (uint8_t)(byteCount - 1);
        m.crcOffset = (uint8_t)(byteCount - 1);
        return m;
    }

    // Try complement of sum
    if ((uint8_t)(~s + 1) == bits.getByte(byteCount - 1)) {
        m.found = true; m.name = "SUM-complement";
        m.dataLen = (uint8_t)(byteCount - 1);
        m.crcOffset = (uint8_t)(byteCount - 1);
        return m;
    }

    // Try CRC skipping first byte (preamble)
    if (byteCount >= 3) {
        for (size_t p = 0; p < kPolyCount; p++) {
            uint8_t crc = CRC::crc8(bits.data() + 1, byteCount - 2,
                                    kPolys[p].poly, kPolys[p].init);
            if (crc == bits.getByte(byteCount - 1)) {
                m.found     = true;
                m.polyIndex = (uint8_t)p;
                m.dataStart = 1;
                m.dataLen   = (uint8_t)(byteCount - 2);
                m.crcOffset = (uint8_t)(byteCount - 1);
                m.initVal   = kPolys[p].init;
                m.name      = kPolys[p].name;
                return m;
            }
        }
    }

    return m;
}

void ReverseEngineer::computePositionalEntropy(const BitStream& bits,
                                                size_t nbits, float* entropy) {
    // Single-frame entropy: based on neighbourhood patterns
    // Group bits in nibbles and measure how "interesting" each position is
    for (size_t i = 0; i < nbits && i < RE_MAX_BITS; i++) {
        // Simple heuristic: count transitions around this bit
        int transitions = 0;
        int window = 4;
        for (int j = -window; j < window; j++) {
            int pos = (int)i + j;
            int posNext = pos + 1;
            if (pos >= 0 && posNext < (int)nbits) {
                if (bits.getBit(pos) != bits.getBit(posNext)) transitions++;
            }
        }
        entropy[i] = transitions / (float)(window * 2);
    }
}

void ReverseEngineer::inferFieldsSingle(const BitStream& bits, size_t nbits,
                                         DiscoverResult& result) {
    result.fieldCount = 0;

    // Heuristic 1: First 8 bits → likely ID or rolling code
    if (nbits >= 8 && result.fieldCount < 8) {
        FieldCandidate& f = result.fields[result.fieldCount++];
        f.type       = FieldType::ROLLING_ID;
        f.startBit   = 0;
        f.length     = 8;
        f.confidence = 0.6f;
        f.lastValue  = (int32_t)bits.getBits(0, 8);
        snprintf(f.label, sizeof(f.label), "Rolling ID");
    }

    // Heuristic 2: Scan for 12-bit temperature-like values
    for (size_t off = 8; off + 12 <= nbits; off++) {
        int16_t raw = (int16_t)bits.getBits(off, 12);
        if (raw & 0x800) raw |= 0xF000;

        float t1 = raw / 10.0f;
        float t2 = (raw - 400) / 10.0f;
        float t3 = (raw - 500) / 10.0f;

        bool isTemp = (t1 > -20.0f && t1 < 55.0f) ||
                      (t2 > -20.0f && t2 < 55.0f) ||
                      (t3 > -20.0f && t3 < 55.0f);

        if (isTemp && result.fieldCount < 8) {
            FieldCandidate& f = result.fields[result.fieldCount++];
            f.type       = FieldType::TEMPERATURE;
            f.startBit   = (uint8_t)off;
            f.length     = 12;
            f.confidence = 0.5f;
            f.lastValue  = raw;
            if (t1 > -20 && t1 < 55)      f.decodedValue = t1;
            else if (t2 > -20 && t2 < 55) f.decodedValue = t2;
            else                          f.decodedValue = t3;
            snprintf(f.label, sizeof(f.label), "Temp? %.1fC", f.decodedValue);
            break;   // only first candidate
        }
    }

    // Heuristic 3: Scan for 8-bit humidity (10–99)
    for (size_t off = 16; off + 8 <= nbits; off++) {
        uint8_t val = (uint8_t)bits.getBits(off, 8);
        if (val >= 15 && val <= 95 && result.fieldCount < 8) {
            FieldCandidate& f = result.fields[result.fieldCount++];
            f.type       = FieldType::HUMIDITY;
            f.startBit   = (uint8_t)off;
            f.length     = 8;
            f.confidence = 0.4f;
            f.lastValue  = val;
            f.decodedValue = (float)val;
            snprintf(f.label, sizeof(f.label), "Humidity? %u%%", val);
            break;
        }
    }

    // Heuristic 4: CRC field (from brute-force result)
    if (result.crc.found && result.fieldCount < 8) {
        FieldCandidate& f = result.fields[result.fieldCount++];
        f.type       = FieldType::CHECKSUM;
        f.startBit   = result.crc.crcOffset * 8;
        f.length     = 8;
        f.confidence = 0.95f;
        f.lastValue  = bits.getByte(result.crc.crcOffset);
        snprintf(f.label, sizeof(f.label), "%s", result.crc.name);
    }

    // Heuristic 5: Single-bit battery flag (high bits near end)
    if (nbits >= 32 && result.fieldCount < 8) {
        // Check common positions for battery bits
        uint8_t positions[] = { 8, 9, 20, 24, (uint8_t)(nbits - 8) };
        for (uint8_t pos : positions) {
            if (pos < nbits) {
                FieldCandidate& f = result.fields[result.fieldCount++];
                f.type       = FieldType::BATTERY;
                f.startBit   = pos;
                f.length     = 1;
                f.confidence = 0.2f;
                f.lastValue  = bits.getBit(pos);
                snprintf(f.label, sizeof(f.label), "Battery? bit%u", pos);
                break;
            }
        }
    }
}

bool ReverseEngineer::discover(const AnalysisResult& frame,
                                DiscoverResult& result) {
    memset(&result, 0, sizeof(DiscoverResult));
    result.valid = false;

    if (!frame.valid) return false;

    result.encoding    = frame.cluster.encoding;
    result.shortPulse  = frame.cluster.shortPulse;
    result.longPulse   = frame.cluster.longPulse;
    result.ratio       = frame.cluster.ratio;
    result.repeatCount = frame.cluster.repeatCount;
    result.syncPulse   = frame.cluster.syncPulse;

    // Decode bits based on detected encoding
    size_t nbits = 0;
    switch (result.encoding) {
        case EncodingType::PWM:
            nbits = Decoder::decodePWM(
                frame.durations, frame.count,
                result.shortPulse, result.longPulse,
                0.35f, result.bits);
            break;
        case EncodingType::PULSE_DISTANCE:
            nbits = Decoder::decodePulseDistance(
                frame.durations, frame.count,
                result.shortPulse, result.shortPulse, result.longPulse,
                0.35f, result.bits);
            break;
        case EncodingType::MANCHESTER:
            nbits = Manchester::decode(
                frame.durations, frame.levels,
                frame.count, result.shortPulse, 0.35f, result.bits);
            break;
        default:
            return false;
    }

    if (nbits < 8) return false;
    result.bitCount = nbits;

    // CRC brute-force
    result.crc = bruteForceCRC(result.bits, result.bits.byteCount());

    // Entropy analysis
    computePositionalEntropy(result.bits, nbits, result.bitEntropy);

    // Field inference
    inferFieldsSingle(result.bits, nbits, result);

    result.valid = true;
    return true;
}

// ═════════════════════════════════════════════════════════════════════
//  LEARN MODE
// ═════════════════════════════════════════════════════════════════════

void ReverseEngineer::learnStart(size_t targetCaptures) {
    memset(&_learn, 0, sizeof(LearnResult));
    memset(_captures, 0, sizeof(_captures));
    memset(_captureBitLen, 0, sizeof(_captureBitLen));
    _learn.active      = true;
    _learn.complete    = false;
    _learn.targetCount = (targetCaptures > RE_MAX_CAPTURES)
                         ? RE_MAX_CAPTURES : targetCaptures;
    _learn.captureCount= 0;
    Serial.printf("[LEARN] Session started. Waiting for %u captures...\n",
                  (unsigned)_learn.targetCount);
}

bool ReverseEngineer::learnFeed(const AnalysisResult& frame) {
    if (!_learn.active || _learn.complete) return false;
    if (!frame.valid) return false;

    // Decode bits
    BitStream bits;
    size_t nbits = 0;
    switch (frame.cluster.encoding) {
        case EncodingType::PWM:
            nbits = Decoder::decodePWM(
                frame.durations, frame.count,
                frame.cluster.shortPulse, frame.cluster.longPulse,
                0.35f, bits);
            break;
        case EncodingType::PULSE_DISTANCE:
            nbits = Decoder::decodePulseDistance(
                frame.durations, frame.count,
                frame.cluster.shortPulse, frame.cluster.shortPulse,
                frame.cluster.longPulse, 0.35f, bits);
            break;
        case EncodingType::MANCHESTER:
            nbits = Manchester::decode(
                frame.durations, frame.levels,
                frame.count, frame.cluster.shortPulse, 0.35f, bits);
            break;
        default:
            return false;
    }

    if (nbits < 8 || nbits > RE_MAX_BITS) return false;

    // First capture sets the expected length and signature
    if (_learn.captureCount == 0) {
        _learn.bitLength = nbits;
        _learn.signature = 5381;
        _learn.signature = _learn.signature * 33 + frame.cluster.shortPulse / 10;
        _learn.signature = _learn.signature * 33 + frame.cluster.longPulse / 10;
        _learn.signature = _learn.signature * 33 + (uint32_t)nbits;
        // Initialise min/max
        for (size_t i = 0; i < RE_MAX_BITS; i++) {
            _learn.minValues[i] = INT32_MAX;
            _learn.maxValues[i] = INT32_MIN;
        }
    }

    // Reject frames with different bit length (different device?)
    if (nbits != _learn.bitLength) return false;

    size_t idx = _learn.captureCount;
    memcpy(_captures[idx], bits.data(), bits.byteCount());
    _captureBitLen[idx] = nbits;

    // Compare with previous capture for change tracking
    if (idx > 0) {
        for (size_t b = 0; b < nbits; b++) {
            uint8_t curr = (bits.data()[b / 8] >> (7 - (b % 8))) & 1;
            uint8_t prev = (_captures[idx - 1][b / 8] >> (7 - (b % 8))) & 1;
            if (curr != prev) {
                _learn.changeCount[b]++;
            }
        }
    }

    _learn.captureCount++;
    Serial.printf("[LEARN] Capture %u/%u (bits=%u)\n",
                  (unsigned)_learn.captureCount,
                  (unsigned)_learn.targetCount,
                  (unsigned)nbits);

    if (_learn.captureCount >= _learn.targetCount) {
        learnFinish();
        return true;
    }
    return false;
}

void ReverseEngineer::classifyBits() {
    size_t n = _learn.captureCount;
    if (n < 2) return;

    for (size_t b = 0; b < _learn.bitLength; b++) {
        _learn.changeRate[b] = (float)_learn.changeCount[b] / (float)(n - 1);

        if (_learn.changeRate[b] < 0.01f) {
            _learn.bitClass[b] = BitClass::CONSTANT;
        } else if (_learn.changeRate[b] < 0.10f) {
            _learn.bitClass[b] = BitClass::SLOW;
        } else if (_learn.changeRate[b] < 0.40f) {
            _learn.bitClass[b] = BitClass::DRIFT;
        } else {
            _learn.bitClass[b] = BitClass::RANDOM;
        }
    }
}

void ReverseEngineer::detectTemperatureFields() {
    // Look for 12-bit windows where values drift slowly
    for (size_t off = 0; off + 12 <= _learn.bitLength; off++) {
        // Check if this window has DRIFT-classified bits
        int driftBits = 0;
        for (size_t b = off; b < off + 12; b++) {
            if (_learn.bitClass[b] == BitClass::DRIFT ||
                _learn.bitClass[b] == BitClass::SLOW) {
                driftBits++;
            }
        }
        if (driftBits < 3) continue;

        // Extract values across all captures and check range
        int32_t minV = INT32_MAX, maxV = INT32_MIN;
        bool valid = true;
        for (size_t c = 0; c < _learn.captureCount; c++) {
            BitStream bs;
            for (size_t i = 0; i < _learn.bitLength; i++) {
                bs.addBit((_captures[c][i / 8] >> (7 - (i % 8))) & 1);
            }
            int16_t raw = (int16_t)bs.getBits(off, 12);
            if (raw & 0x800) raw |= 0xF000;

            if (raw < minV) minV = raw;
            if (raw > maxV) maxV = raw;
        }

        // Temperature fields have small variance (device at room temp)
        int32_t range = maxV - minV;
        float meanV = (minV + maxV) / 2.0f;

        // Check if it looks like temperature
        bool plausible = false;
        float decoded = 0;
        if (meanV / 10.0f > -30 && meanV / 10.0f < 60 && range < 50) {
            plausible = true; decoded = meanV / 10.0f;
        } else if ((meanV - 400) / 10.0f > -30 && (meanV - 400) / 10.0f < 60 && range < 50) {
            plausible = true; decoded = (meanV - 400) / 10.0f;
        } else if ((meanV - 500) / 10.0f > -30 && (meanV - 500) / 10.0f < 60 && range < 50) {
            plausible = true; decoded = (meanV - 500) / 10.0f;
        }

        if (plausible && _learn.fieldCount < 12) {
            FieldCandidate& f = _learn.fields[_learn.fieldCount++];
            f.type       = FieldType::TEMPERATURE;
            f.startBit   = (uint8_t)off;
            f.length     = 12;
            f.confidence = 0.85f;
            f.decodedValue = decoded;
            snprintf(f.label, sizeof(f.label), "Temperature");
            return;   // only first match
        }
    }
}

void ReverseEngineer::detectHumidityFields() {
    for (size_t off = 0; off + 8 <= _learn.bitLength; off++) {
        bool allValid = true;
        int32_t minV = 255, maxV = 0;

        for (size_t c = 0; c < _learn.captureCount; c++) {
            BitStream bs;
            for (size_t i = 0; i < _learn.bitLength; i++) {
                bs.addBit((_captures[c][i / 8] >> (7 - (i % 8))) & 1);
            }
            uint8_t val = (uint8_t)bs.getBits(off, 8);
            if (val < 10 || val > 99) { allValid = false; break; }
            if (val < minV) minV = val;
            if (val > maxV) maxV = val;
        }

        if (allValid && (maxV - minV) < 15 && _learn.fieldCount < 12) {
            FieldCandidate& f = _learn.fields[_learn.fieldCount++];
            f.type       = FieldType::HUMIDITY;
            f.startBit   = (uint8_t)off;
            f.length     = 8;
            f.confidence = 0.80f;
            f.decodedValue = (minV + maxV) / 2.0f;
            snprintf(f.label, sizeof(f.label), "Humidity");
            return;
        }
    }
}

void ReverseEngineer::detectRollingCodes() {
    for (size_t off = 0; off + 8 <= _learn.bitLength; off++) {
        int randomBits = 0;
        for (size_t b = off; b < off + 8; b++) {
            if (_learn.bitClass[b] == BitClass::RANDOM) randomBits++;
        }
        if (randomBits < 5) continue;

        // Check if value is consistent within session (rolling code stays same)
        // or changes every power cycle
        bool allSame = true;
        BitStream first;
        for (size_t i = 0; i < _learn.bitLength; i++) {
            first.addBit((_captures[0][i / 8] >> (7 - (i % 8))) & 1);
        }
        uint8_t firstVal = (uint8_t)first.getBits(off, 8);

        for (size_t c = 1; c < _learn.captureCount; c++) {
            BitStream bs;
            for (size_t i = 0; i < _learn.bitLength; i++) {
                bs.addBit((_captures[c][i / 8] >> (7 - (i % 8))) & 1);
            }
            if (bs.getBits(off, 8) != firstVal) { allSame = false; break; }
        }

        if (allSame && _learn.fieldCount < 12) {
            FieldCandidate& f = _learn.fields[_learn.fieldCount++];
            f.type       = FieldType::ROLLING_ID;
            f.startBit   = (uint8_t)off;
            f.length     = 8;
            f.confidence = 0.75f;
            f.lastValue  = firstVal;
            snprintf(f.label, sizeof(f.label), "Rolling ID");
            return;
        }
    }
}

void ReverseEngineer::detectBatteryBits() {
    for (size_t b = 0; b < _learn.bitLength; b++) {
        if (_learn.bitClass[b] == BitClass::CONSTANT ||
            _learn.bitClass[b] == BitClass::SLOW) {
            // Single constant bit surrounded by varying bits = battery candidate
            bool leftVaries  = (b > 0 && _learn.bitClass[b - 1] != BitClass::CONSTANT);
            bool rightVaries = (b + 1 < _learn.bitLength &&
                                _learn.bitClass[b + 1] != BitClass::CONSTANT);
            if (leftVaries && rightVaries && _learn.fieldCount < 12) {
                FieldCandidate& f = _learn.fields[_learn.fieldCount++];
                f.type       = FieldType::BATTERY;
                f.startBit   = (uint8_t)b;
                f.length     = 1;
                f.confidence = 0.50f;
                uint8_t val = (_captures[0][b / 8] >> (7 - (b % 8))) & 1;
                f.lastValue  = val;
                snprintf(f.label, sizeof(f.label), "Battery");
                return;
            }
        }
    }
}

void ReverseEngineer::detectConstantBlocks() {
    size_t start = 0;
    bool inBlock = false;

    for (size_t b = 0; b <= _learn.bitLength; b++) {
        bool isConst = (b < _learn.bitLength &&
                        _learn.bitClass[b] == BitClass::CONSTANT);
        if (isConst && !inBlock) {
            start = b; inBlock = true;
        } else if (!isConst && inBlock) {
            size_t len = b - start;
            if (len >= 4 && _learn.fieldCount < 12) {
                FieldCandidate& f = _learn.fields[_learn.fieldCount++];
                f.type     = FieldType::CONSTANT_BLOCK;
                f.startBit = (uint8_t)start;
                f.length   = (uint8_t)len;
                f.confidence = 1.0f;
                snprintf(f.label, sizeof(f.label), "Constant");
            }
            inBlock = false;
        }
    }
}

void ReverseEngineer::learnFinish() {
    _learn.active   = false;
    _learn.complete = true;

    Serial.printf("\n[LEARN] Session complete: %u captures analysed\n",
                  (unsigned)_learn.captureCount);

    // Step 1: Classify every bit
    classifyBits();

    // Step 2: CRC brute-force on first capture
    BitStream first;
    for (size_t i = 0; i < _learn.bitLength; i++) {
        first.addBit((_captures[0][i / 8] >> (7 - (i % 8))) & 1);
    }
    _learn.crc = bruteForceCRC(first, first.byteCount());

    // Step 3: Field detection (order matters – more specific first)
    _learn.fieldCount = 0;
    detectRollingCodes();
    detectTemperatureFields();
    detectHumidityFields();
    detectBatteryBits();

    // CRC field
    if (_learn.crc.found && _learn.fieldCount < 12) {
        FieldCandidate& f = _learn.fields[_learn.fieldCount++];
        f.type       = FieldType::CHECKSUM;
        f.startBit   = _learn.crc.crcOffset * 8;
        f.length     = 8;
        f.confidence = 0.95f;
        snprintf(f.label, sizeof(f.label), "%s", _learn.crc.name);
    }

    detectConstantBlocks();

    printLearn(_learn);
}

// ═════════════════════════════════════════════════════════════════════
//  PRINT METHODS
// ═════════════════════════════════════════════════════════════════════

static const char* fieldTypeName(FieldType t) {
    switch (t) {
        case FieldType::ROLLING_ID:      return "Rolling ID";
        case FieldType::TEMPERATURE:     return "Temperature";
        case FieldType::HUMIDITY:        return "Humidity";
        case FieldType::BATTERY:         return "Battery";
        case FieldType::CHANNEL:         return "Channel";
        case FieldType::CHECKSUM:        return "Checksum";
        case FieldType::CONSTANT_BLOCK:  return "Constant";
        case FieldType::UNKNOWN_VARYING: return "Unknown (varying)";
        default:                         return "?";
    }
}

static const char* bitClassName(BitClass c) {
    switch (c) {
        case BitClass::CONSTANT: return "CONST";
        case BitClass::SLOW:     return "SLOW ";
        case BitClass::DRIFT:    return "DRIFT";
        case BitClass::RANDOM:   return "RAND ";
        default:                 return "?    ";
    }
}

void ReverseEngineer::printDiscover(const DiscoverResult& r) {
    if (!r.valid) return;

    char hex[130];
    r.bits.toHex(hex, sizeof(hex));

    Serial.println(F("\n╔═══════════════════════════════════════════════╗"));
    Serial.println(F("║          SIGNAL DISCOVERY REPORT              ║"));
    Serial.println(F("╠═══════════════════════════════════════════════╣"));
    Serial.printf( "║ Encoding:     %-30s  ║\n", Cluster::encodingName(r.encoding));
    Serial.printf( "║ Short pulse:  %-4u µs                          ║\n", r.shortPulse);
    Serial.printf( "║ Long pulse:   %-4u µs                          ║\n", r.longPulse);
    Serial.printf( "║ Ratio:        %-6.2f                            ║\n", r.ratio);
    if (r.syncPulse > 0)
        Serial.printf("║ Sync pulse:   %-4u µs                          ║\n", r.syncPulse);
    Serial.printf( "║ Bit count:    %-3u                               ║\n", (unsigned)r.bitCount);
    Serial.printf( "║ Repeats:      %-2u                                ║\n", (unsigned)r.repeatCount);
    Serial.printf( "║ Raw hex:      %-36s║\n", hex);
    Serial.println(F("╠═══════════════════════════════════════════════╣"));

    // Bit visualization
    Serial.println(F("║ Bit stream:                                   ║"));
    Serial.print(  "║ ");
    for (size_t i = 0; i < r.bitCount && i < 64; i++) {
        Serial.print(r.bits.getBit(i) ? '1' : '0');
        if ((i + 1) % 8 == 0) Serial.print(' ');
    }
    Serial.println();

    // CRC
    Serial.println(F("╠═══════════════════════════════════════════════╣"));
    if (r.crc.found) {
        Serial.printf("║ CRC:          %s ✓ (bytes %u-%u → byte %u)    ║\n",
                      r.crc.name, r.crc.dataStart,
                      r.crc.dataStart + r.crc.dataLen - 1,
                      r.crc.crcOffset);
    } else {
        Serial.println(F("║ CRC:          Not identified                  ║"));
    }

    // Fields
    Serial.println(F("╠═══════════════════════════════════════════════╣"));
    Serial.println(F("║ CANDIDATE FIELDS:                             ║"));
    for (size_t i = 0; i < r.fieldCount; i++) {
        const FieldCandidate& f = r.fields[i];
        Serial.printf("║  bits %-3u-%-3u  %-14s  conf=%.0f%%",
                      f.startBit, f.startBit + f.length - 1,
                      fieldTypeName(f.type), f.confidence * 100.0f);
        if (f.type == FieldType::TEMPERATURE) {
            Serial.printf("  → %.1f°C", f.decodedValue);
        } else if (f.type == FieldType::HUMIDITY) {
            Serial.printf("  → %u%%", (unsigned)f.lastValue);
        } else if (f.type == FieldType::ROLLING_ID) {
            Serial.printf("  → 0x%02X", (unsigned)f.lastValue);
        }
        Serial.println();
    }
    Serial.println(F("╚═══════════════════════════════════════════════╝"));
}

void ReverseEngineer::printLearn(const LearnResult& r) {
    if (!r.complete) return;

    Serial.println(F("\n╔═══════════════════════════════════════════════╗"));
    Serial.println(F("║          LEARN SESSION RESULTS                ║"));
    Serial.printf( "║ Captures:    %u                                ║\n",
                    (unsigned)r.captureCount);
    Serial.printf( "║ Bit length:  %u                                ║\n",
                    (unsigned)r.bitLength);
    Serial.printf( "║ Signature:   0x%08X                       ║\n", r.signature);
    Serial.println(F("╠═══════════════════════════════════════════════╣"));

    // Bit stability map
    Serial.println(F("║ BIT STABILITY MAP:                            ║"));
    Serial.print(  "║ Class: ");
    for (size_t b = 0; b < r.bitLength && b < 64; b++) {
        switch (r.bitClass[b]) {
            case BitClass::CONSTANT: Serial.print('.'); break;
            case BitClass::SLOW:     Serial.print('s'); break;
            case BitClass::DRIFT:    Serial.print('~'); break;
            case BitClass::RANDOM:   Serial.print('#'); break;
            default:                 Serial.print('?'); break;
        }
        if ((b + 1) % 8 == 0) Serial.print(' ');
    }
    Serial.println();
    Serial.println(F("║ Legend: .=constant s=slow ~=drift #=random     ║"));

    // Change rates
    Serial.println(F("╠═══════════════════════════════════════════════╣"));
    Serial.println(F("║ CHANGE RATES (per bit):                       ║"));
    for (size_t b = 0; b < r.bitLength; b += 8) {
        Serial.printf("║ %3u: ", (unsigned)b);
        for (size_t i = b; i < b + 8 && i < r.bitLength; i++) {
            Serial.printf("%5.1f%%", r.changeRate[i] * 100.0f);
        }
        Serial.println();
    }

    // Inferred fields
    Serial.println(F("╠═══════════════════════════════════════════════╣"));
    Serial.println(F("║ INFERRED PROTOCOL MAP:                        ║"));
    for (size_t i = 0; i < r.fieldCount; i++) {
        const FieldCandidate& f = r.fields[i];
        Serial.printf("║  bits %-3u-%-3u → %-14s (conf %.0f%%)",
                      f.startBit, f.startBit + f.length - 1,
                      f.label, f.confidence * 100.0f);
        if (f.type == FieldType::TEMPERATURE)
            Serial.printf("  ~%.1f°C", f.decodedValue);
        else if (f.type == FieldType::HUMIDITY)
            Serial.printf("  ~%.0f%%", f.decodedValue);
        else if (f.type == FieldType::ROLLING_ID)
            Serial.printf("  =0x%02X", (unsigned)f.lastValue);
        Serial.println();
    }

    // CRC
    if (r.crc.found) {
        Serial.printf("║ Checksum:     %s ✓\n", r.crc.name);
    }

    Serial.println(F("╚═══════════════════════════════════════════════╝"));
}
