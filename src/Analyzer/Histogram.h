/**
 * @file Histogram.h
 * @brief Pulse duration histogram for signal analysis.
 */
#pragma once

#include <cstdint>
#include <cstddef>
#include "../Config.h"

/**
 * @struct HistogramBin
 * @brief A single bin accumulating pulse counts for a duration range.
 */
struct HistogramBin {
    uint16_t center;    ///< Representative duration (µs)
    uint16_t count;     ///< Number of pulses in this bin
    uint16_t minVal;    ///< Minimum duration seen
    uint16_t maxVal;    ///< Maximum duration seen
};

/**
 * @class Histogram
 * @brief Builds a frequency histogram from an array of pulse durations.
 */
class Histogram {
public:
    Histogram();

    /** Build histogram from raw pulse durations. */
    void build(const uint16_t* durations, size_t count);

    /** Number of non-empty bins. */
    size_t binCount() const { return _binCount; }

    /** Access a bin. */
    const HistogramBin& bin(size_t idx) const { return _bins[idx]; }

    /** Find the bin closest to a given duration. */
    int findBin(uint16_t duration) const;

    /** Print histogram to Serial. */
    void print() const;

    /** Clear all bins. */
    void clear();

private:
    HistogramBin _bins[HISTOGRAM_BINS];
    size_t       _binCount = 0;
};
