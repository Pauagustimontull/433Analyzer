/**
 * @file UnknownPWM.h
 * @brief Automatic inference decoder for unknown PWM-encoded signals.
 *
 * When no known protocol matches, this decoder attempts to:
 *   1. Decode the raw bits using the detected short/long pulse widths.
 *   2. Infer bit length, sync pattern, and possible data fields.
 *   3. Attempt CRC validation with common polynomials.
 *   4. Identify potential temperature/humidity fields by heuristics.
 *   5. Learn from repeated receptions of the same device.
 */
#pragma once

#include "../Decoder/Decoder.h"
#include "../Utils/CRC.h"

/**
 * @struct LearnedDevice
 * @brief Accumulated knowledge about a repeatedly-seen unknown device.
 */
struct LearnedDevice {
    uint32_t signature  = 0;     ///< Hash of timing pattern
    uint16_t seenCount  = 0;     ///< How many times we've seen it
    uint8_t  bitLength  = 0;     ///< Consistent frame bit length
    uint8_t  idOffset   = 0;     ///< Suspected ID field offset
    uint8_t  idLength   = 0;     ///< Suspected ID field length
    uint8_t  tempOffset = 0;     ///< Suspected temperature offset
    uint8_t  tempLength = 0;     ///< Suspected temperature length
    uint8_t  humOffset  = 0;     ///< Suspected humidity offset
    uint8_t  humLength  = 0;     ///< Suspected humidity length
    uint8_t  crcType    = 0;     ///< 0=unknown, 1=crc8, 2=xor, 3=sum
};

class UnknownPWMDecoder : public Decoder {
public:
    const char* name() const override { return "Unknown-PWM"; }

    bool detect(const AnalysisResult& frame) override;
    bool decode(const AnalysisResult& frame) override;
    size_t toJSON(char* buf, size_t bufLen) const override;
    void print() const override;
    void reset() override;

    /** Access the learning database (for persistence). */
    LearnedDevice* devices() { return _devices; }
    size_t deviceCount() const { return _deviceCount; }

private:
    static constexpr size_t MAX_LEARNED = 16;

    BitStream _bits;
    bool      _valid = false;

    // Current frame info
    uint32_t _signature  = 0;
    size_t   _bitCount   = 0;
    uint8_t  _crcMethod  = 0;    // 0=none found
    bool     _crcOk      = false;

    // Inferred fields
    int      _possibleTemp = -999;
    int      _possibleHum  = -1;
    uint8_t  _possibleId   = 0;

    // Learning database
    LearnedDevice _devices[MAX_LEARNED];
    size_t        _deviceCount = 0;

    /** Compute a signature from timing parameters. */
    uint32_t computeSignature(const AnalysisResult& frame) const;

    /** Try common CRC algorithms on the decoded bytes. */
    bool tryCRC(const uint8_t* data, size_t len);

    /** Heuristic: look for temperature-like fields (reasonable range). */
    void inferFields(const BitStream& bits, size_t nbits);

    /** Update learning database. */
    void updateLearning(uint32_t sig, size_t nbits);
};
