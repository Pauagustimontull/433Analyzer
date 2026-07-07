/**
 * @file PulseAnalyzer.h
 * @brief Top-level signal analyzer – orchestrates Histogram + Cluster.
 *
 * Takes a raw pulse frame and produces a complete analysis result
 * that protocol decoders can use.
 */
#pragma once

#include <cstdint>
#include <cstddef>
#include "Histogram.h"
#include "Cluster.h"

/**
 * @struct AnalysisResult
 * @brief Complete analysis of a single captured pulse frame.
 */
struct AnalysisResult {
    uint16_t*     durations = nullptr;
    uint8_t*      levels    = nullptr;
    size_t        count     = 0;

    Histogram     histogram;
    ClusterResult cluster;

    bool          valid     = false;    ///< True if analysis succeeded
};

/**
 * @class PulseAnalyzer
 * @brief Facade for the analysis pipeline (Histogram → Cluster).
 */
class PulseAnalyzer {
public:
    /**
     * Analyse a pulse frame.
     * @param durations  Array of durations (µs).
     * @param levels     Array of levels (0/1).
     * @param count      Number of pulses.
     * @param[out] result Filled analysis result.
     * @return true if analysis produced a valid result.
     */
    bool analyse(uint16_t* durations, uint8_t* levels, size_t count,
                 AnalysisResult& result);

    /** Print the full analysis to Serial. */
    static void printResult(const AnalysisResult& r);
};
