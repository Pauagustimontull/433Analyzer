/**
 * @file Cluster.h
 * @brief Identifies short/long pulse clusters and computes ratios.
 */
#pragma once

#include <cstdint>
#include <cstddef>
#include "Histogram.h"

/**
 * @enum EncodingType
 * @brief Detected encoding scheme for a pulse train.
 */
enum class EncodingType : uint8_t {
    UNKNOWN = 0,
    PWM,                ///< Pulse Width Modulation (short/long mark, fixed space)
    MANCHESTER,         ///< Manchester (short = half-bit, long = full-bit)
    PULSE_DISTANCE,     ///< Fixed mark, variable space (short/long gap)
    PULSE_POSITION      ///< Rare – pulse position modulation
};

/**
 * @struct ClusterResult
 * @brief Output of the clustering analysis.
 */
struct ClusterResult {
    EncodingType encoding = EncodingType::UNKNOWN;

    uint16_t shortPulse  = 0;    ///< Short duration (µs)
    uint16_t longPulse   = 0;    ///< Long duration (µs)
    float    ratio       = 0.0f; ///< longPulse / shortPulse
    uint16_t syncPulse   = 0;    ///< Sync/preamble pulse if detected (µs)
    uint16_t gapPulse    = 0;    ///< Inter-frame gap (µs)

    size_t   repeatCount = 0;    ///< Estimated number of frame repeats
    size_t   bitsPerFrame= 0;    ///< Estimated bits per single frame
};

/**
 * @class Cluster
 * @brief Analyses histogram bins to identify encoding type and pulse params.
 */
class Cluster {
public:
    /**
     * Run cluster analysis on a histogram.
     * @param hist       Histogram to analyse.
     * @param durations  Raw pulse data (for repeat detection).
     * @param count      Pulse count.
     * @return           ClusterResult with detected parameters.
     */
    static ClusterResult analyse(const Histogram& hist,
                                 const uint16_t* durations,
                                 size_t count);

    /** Return encoding type as human-readable string. */
    static const char* encodingName(EncodingType e);
};
