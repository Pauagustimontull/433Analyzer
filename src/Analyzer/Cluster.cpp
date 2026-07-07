/**
 * @file Cluster.cpp
 * @brief Cluster analysis implementation.
 *
 * Strategy:
 *  1. Take the two most frequent histogram bins → short & long.
 *  2. Compute ratio.
 *  3. Ratio ≈ 1 → Manchester.
 *     Ratio ≈ 2–4 → PWM or Pulse Distance (disambiguate by checking
 *     whether the SHORT or LONG duration alternates in even/odd positions).
 */

#include "Cluster.h"
#include "../Config.h"
#include <Arduino.h>
#include <cmath>

const char* Cluster::encodingName(EncodingType e) {
    switch (e) {
        case EncodingType::PWM:            return "PWM";
        case EncodingType::MANCHESTER:     return "Manchester";
        case EncodingType::PULSE_DISTANCE: return "Pulse Distance";
        case EncodingType::PULSE_POSITION: return "Pulse Position";
        default:                           return "Unknown";
    }
}

ClusterResult Cluster::analyse(const Histogram& hist,
                               const uint16_t* durations,
                               size_t count) {
    ClusterResult res;
    if (hist.binCount() < 2) return res;

    // ── Step 1: Find top-2 bins by count ────────────────────────────
    size_t top[2] = { 0, 0 };
    uint16_t topCount[2] = { 0, 0 };

    for (size_t i = 0; i < hist.binCount(); i++) {
        uint16_t c = hist.bin(i).count;
        if (c > topCount[0]) {
            topCount[1] = topCount[0];
            top[1] = top[0];
            topCount[0] = c;
            top[0] = i;
        } else if (c > topCount[1]) {
            topCount[1] = c;
            top[1] = i;
        }
    }

    uint16_t a = hist.bin(top[0]).center;
    uint16_t b = hist.bin(top[1]).center;

    // Ensure short < long
    if (a > b) {
        std::swap(a, b);
        std::swap(top[0], top[1]);
    }

    res.shortPulse = a;
    res.longPulse  = b;
    res.ratio      = (a > 0) ? (float)b / (float)a : 0.0f;

    // ── Step 2: Check for sync pulse (3rd prominent bin, much longer) ──
    if (hist.binCount() >= 3) {
        for (size_t i = 0; i < hist.binCount(); i++) {
            if (i == top[0] || i == top[1]) continue;
            uint16_t c = hist.bin(i).center;
            if (c > b * 2 && hist.bin(i).count >= 2) {
                res.syncPulse = c;
                break;
            }
        }
    }

    // ── Step 3: Determine encoding ──────────────────────────────────
    if (res.ratio >= MANCHESTER_RATIO_MIN && res.ratio <= MANCHESTER_RATIO_MAX) {
        // Ratio ≈ 1 → Could be Manchester
        // Verify: in Manchester, short+short pairs OR long singles alternate
        res.encoding = EncodingType::MANCHESTER;
    } else if (res.ratio >= PWM_RATIO_MIN && res.ratio <= PWM_RATIO_MAX) {
        /*
         * Ratio ≈ 2–4.  Could be PWM or Pulse Distance.
         *
         * PWM:   Marks vary (short/long), spaces constant.
         *        → Odd-position durations cluster tightly.
         * PD:    Marks constant, spaces vary (short/long).
         *        → Even-position durations cluster tightly.
         *
         * Check variance of even vs odd positions.
         */
        float sumEven = 0, sumOdd = 0;
        float sum2Even = 0, sum2Odd = 0;
        size_t nEven = 0, nOdd = 0;

        for (size_t i = 0; i < count; i++) {
            float d = (float)durations[i];
            if (i % 2 == 0) {
                sumEven += d;
                sum2Even += d * d;
                nEven++;
            } else {
                sumOdd += d;
                sum2Odd += d * d;
                nOdd++;
            }
        }

        float varEven = (nEven > 1) ?
            (sum2Even - sumEven * sumEven / nEven) / (nEven - 1) : 1e9f;
        float varOdd  = (nOdd > 1) ?
            (sum2Odd  - sumOdd  * sumOdd  / nOdd)  / (nOdd  - 1) : 1e9f;

        // Low variance = fixed duration → that position carries no data.
        if (varOdd < varEven * 0.3f) {
            // Odd positions are fixed → marks carry data → PWM
            res.encoding = EncodingType::PWM;
        } else if (varEven < varOdd * 0.3f) {
            // Even positions are fixed → spaces carry data → Pulse Distance
            res.encoding = EncodingType::PULSE_DISTANCE;
        } else {
            // Ambiguous – default to PWM (more common)
            res.encoding = EncodingType::PWM;
        }
    } else {
        // Ratio > 4 – unusual, might be pulse-position or noise
        res.encoding = EncodingType::UNKNOWN;
    }

    // ── Step 4: Estimate bits per frame ─────────────────────────────
    // In PWM/PD, each bit = 2 pulses (mark + space).
    // In Manchester, each bit = 1–2 pulses.
    if (res.encoding == EncodingType::MANCHESTER) {
        res.bitsPerFrame = count / 2;       // rough estimate
    } else {
        res.bitsPerFrame = count / 2;
    }

    // ── Step 5: Detect repeats ──────────────────────────────────────
    // Look for a sync pulse pattern that divides the frame
    if (res.syncPulse > 0) {
        size_t syncCount = 0;
        for (size_t i = 0; i < count; i++) {
            float rel = fabsf((float)durations[i] - (float)res.syncPulse) /
                        (float)res.syncPulse;
            if (rel < 0.2f) syncCount++;
        }
        res.repeatCount = (syncCount > 0) ? syncCount : 1;
        if (res.repeatCount > 0 && count > 0) {
            res.bitsPerFrame = (count / res.repeatCount) / 2;
        }
    } else {
        res.repeatCount = 1;
    }

    return res;
}
