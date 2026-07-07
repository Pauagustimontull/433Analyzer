/**
 * @file Histogram.cpp
 * @brief Histogram implementation – adaptive binning via nearest-neighbour.
 */

#include "Histogram.h"
#include <Arduino.h>
#include <cmath>
#include <algorithm>

Histogram::Histogram() {
    clear();
}

void Histogram::clear() {
    _binCount = 0;
    memset(_bins, 0, sizeof(_bins));
}

void Histogram::build(const uint16_t* durations, size_t count) {
    clear();

    for (size_t i = 0; i < count; i++) {
        uint16_t d = durations[i];
        if (d < 50 || d > 10000) continue;   // ignore noise & gaps

        // Try to find an existing bin within tolerance
        int best = -1;
        float bestDist = 1e9f;
        for (size_t b = 0; b < _binCount; b++) {
            float dist = fabsf((float)d - (float)_bins[b].center);
            float relDist = dist / (float)_bins[b].center;
            if (relDist < CLUSTER_TOLERANCE && dist < bestDist) {
                bestDist = dist;
                best = (int)b;
            }
        }

        if (best >= 0) {
            // Merge into existing bin
            _bins[best].count++;
            if (d < _bins[best].minVal) _bins[best].minVal = d;
            if (d > _bins[best].maxVal) _bins[best].maxVal = d;
            // Update center as running average
            _bins[best].center = (uint16_t)(
                ((uint32_t)_bins[best].center * (_bins[best].count - 1) + d) /
                _bins[best].count
            );
        } else if (_binCount < HISTOGRAM_BINS) {
            // Create new bin
            _bins[_binCount] = { d, 1, d, d };
            _binCount++;
        }
    }

    // Sort bins by center value (ascending)
    std::sort(_bins, _bins + _binCount,
              [](const HistogramBin& a, const HistogramBin& b) {
                  return a.center < b.center;
              });
}

int Histogram::findBin(uint16_t duration) const {
    int best = -1;
    float bestDist = 1e9f;
    for (size_t i = 0; i < _binCount; i++) {
        float dist = fabsf((float)duration - (float)_bins[i].center);
        if (dist < bestDist) {
            bestDist = dist;
            best = (int)i;
        }
    }
    return best;
}

void Histogram::print() const {
    Serial.println(F("─── Histogram ───"));
    for (size_t i = 0; i < _binCount; i++) {
        Serial.printf("  Bin %u: center=%u µs, count=%u, range=[%u..%u]\n",
                       (unsigned)i, _bins[i].center, _bins[i].count,
                       _bins[i].minVal, _bins[i].maxVal);
    }
}
