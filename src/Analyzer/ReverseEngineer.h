/**
 * @file ReverseEngineer.h
 * @brief Automatic reverse-engineering engine for unknown 433 MHz protocols.
 *
 * Two operating modes:
 *
 * 1. **Discover** – Analyse a single captured frame in depth:
 *    - Entropy per bit position (constant / slow-changing / random)
 *    - Candidate field detection (ID, temperature, humidity, battery, CRC)
 *    - CRC polynomial brute-force
 *    - Sync/preamble identification
 *
 * 2. **Learn** – Accumulate N transmissions from the same device and compute:
 *    - Bit stability map (never changes, always changes, sometimes)
 *    - Rolling code detection (monotonically increasing bits)
 *    - Temperature field inference (slowly drifting value, linear correlation)
 *    - Humidity field inference (8-bit, range 0–100)
 *    - Checksum field inference (last byte matches common CRC/XOR/SUM)
 *    - Battery bit detection (single bit, rarely changes)
 *
 * All analysis is performed on statically-allocated buffers.
 * Zero heap allocations.
 */
#pragma once

#include <cstdint>
#include <cstddef>
#include "../Utils/BitStream.h"
#include "../Utils/CRC.h"
#include "../Analyzer/PulseAnalyzer.h"

// ── Configuration ───────────────────────────────────────────────────
#ifndef RE_MAX_CAPTURES
#define RE_MAX_CAPTURES  100     // Max frames for learn mode
#endif
#ifndef RE_MAX_BITS
#define RE_MAX_BITS      128     // Max bits per frame to analyse
#endif

// ── Bit classification ──────────────────────────────────────────────

enum class BitClass : uint8_t {
    CONSTANT = 0,       ///< Never changes across captures
    SLOW,               ///< Changes < 10% of the time (battery, flags)
    DRIFT,              ///< Changes monotonically (temperature, counter)
    RANDOM,             ///< High entropy (rolling code, ID on power cycle)
    UNKNOWN
};

// ── Field candidate ─────────────────────────────────────────────────

enum class FieldType : uint8_t {
    NONE = 0,
    ROLLING_ID,
    TEMPERATURE,
    HUMIDITY,
    BATTERY,
    CHANNEL,
    CHECKSUM,
    CONSTANT_BLOCK,
    UNKNOWN_VARYING
};

struct FieldCandidate {
    FieldType type      = FieldType::NONE;
    uint8_t   startBit  = 0;
    uint8_t   length    = 0;       ///< Length in bits
    float     confidence= 0.0f;    ///< 0.0 – 1.0
    int32_t   lastValue = 0;       ///< Last decoded raw value
    float     decodedValue = 0.0f; ///< Interpreted value (e.g. °C)
    char      label[20] = {};      ///< Human-readable label
};

// ── CRC match result ────────────────────────────────────────────────

struct CRCMatch {
    bool     found      = false;
    uint8_t  polyIndex  = 0;       ///< Index into polynomial table
    uint8_t  dataStart  = 0;       ///< Start byte of CRC'd region
    uint8_t  dataLen    = 0;       ///< Number of bytes CRC'd
    uint8_t  crcOffset  = 0;       ///< Byte offset of the CRC
    uint8_t  initVal    = 0;       ///< CRC initial value
    const char* name    = nullptr; ///< "CRC-8/0x31", "XOR", etc.
};

// ── Discover result (single frame) ─────────────────────────────────

struct DiscoverResult {
    bool          valid          = false;
    EncodingType  encoding       = EncodingType::UNKNOWN;
    uint16_t      shortPulse     = 0;
    uint16_t      longPulse      = 0;
    float         ratio          = 0.0f;
    size_t        bitCount       = 0;
    size_t        repeatCount    = 0;
    uint16_t      syncPulse      = 0;

    BitStream     bits;

    // Per-bit entropy (from single frame: based on positional patterns)
    float         bitEntropy[RE_MAX_BITS] = {};

    // CRC analysis
    CRCMatch      crc;

    // Field candidates (max 8)
    FieldCandidate fields[8];
    size_t         fieldCount = 0;
};

// ── Learn result (multi-frame) ──────────────────────────────────────

struct LearnResult {
    bool         active      = false;   ///< Learning session in progress
    bool         complete    = false;   ///< Got enough captures
    size_t       targetCount = RE_MAX_CAPTURES;
    size_t       captureCount= 0;
    size_t       bitLength   = 0;       ///< Consistent frame bit length

    // Bit stability map
    BitClass     bitClass[RE_MAX_BITS]  = {};
    uint16_t     changeCount[RE_MAX_BITS] = {};  ///< How many times each bit flipped
    float        changeRate[RE_MAX_BITS]  = {};   ///< Flip rate (0.0 – 1.0)

    // Value tracking per bit window (for drift detection)
    int32_t      lastValues[RE_MAX_BITS] = {};    ///< Last seen value at each window offset
    int32_t      minValues[RE_MAX_BITS]  = {};
    int32_t      maxValues[RE_MAX_BITS]  = {};

    // Inferred fields
    FieldCandidate fields[12];
    size_t         fieldCount = 0;

    // CRC
    CRCMatch     crc;

    // Signature (timing-based hash for matching same device)
    uint32_t     signature   = 0;
};

// ═══════════════════════════════════════════════════════════════════
//  ReverseEngineer
// ═══════════════════════════════════════════════════════════════════

class ReverseEngineer {
public:

    // ── Discover mode (single frame) ────────────────────────────────

    /**
     * Deep analysis of a single captured frame.
     * Call this from the `discover` serial command.
     */
    bool discover(const AnalysisResult& frame, DiscoverResult& result);

    /** Print discover results to Serial in a rich format. */
    static void printDiscover(const DiscoverResult& r);

    // ── Learn mode (multi-frame accumulation) ───────────────────────

    /** Start a learning session.  Captures will be accumulated. */
    void learnStart(size_t targetCaptures = RE_MAX_CAPTURES);

    /** Feed a frame to the learning engine.  Returns true when done. */
    bool learnFeed(const AnalysisResult& frame);

    /** Manually finish learning and compute results. */
    void learnFinish();

    /** Get current learn state. */
    const LearnResult& learnState() const { return _learn; }

    /** Is learning active? */
    bool isLearning() const { return _learn.active; }

    /** Print learn results to Serial. */
    static void printLearn(const LearnResult& r);

private:

    // ── Discover helpers ────────────────────────────────────────────

    /** Brute-force CRC search across common polynomials. */
    CRCMatch bruteForceCRC(const BitStream& bits, size_t byteCount);

    /** Estimate per-bit entropy from positional patterns. */
    void computePositionalEntropy(const BitStream& bits, size_t nbits,
                                  float* entropy);

    /** Heuristic field detection from a single frame. */
    void inferFieldsSingle(const BitStream& bits, size_t nbits,
                           DiscoverResult& result);

    // ── Learn helpers ───────────────────────────────────────────────

    /** Classify bits based on accumulated change statistics. */
    void classifyBits();

    /** Detect temperature-like fields (slowly drifting values). */
    void detectTemperatureFields();

    /** Detect humidity-like fields (8-bit, range 10–99). */
    void detectHumidityFields();

    /** Detect rolling codes (monotonically changing). */
    void detectRollingCodes();

    /** Detect battery bits (single bit, very low change rate). */
    void detectBatteryBits();

    /** Detect constant blocks (never-changing bit groups). */
    void detectConstantBlocks();

    // ── State ───────────────────────────────────────────────────────

    LearnResult _learn;

    // Capture storage for learn mode (bit arrays, not full pulses)
    uint8_t  _captures[RE_MAX_CAPTURES][BitStream::MAX_BYTES] = {};
    size_t   _captureBitLen[RE_MAX_CAPTURES] = {};
};
