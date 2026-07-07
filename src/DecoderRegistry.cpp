/**
 * @file DecoderRegistry.cpp
 * @brief DecoderRegistry implementation – no heap, no ownership.
 */

#include "DecoderRegistry.h"

bool DecoderRegistry::add(Decoder* decoder) {
    if (_count >= RF433_MAX_DECODERS || !decoder) return false;
    _decoders[_count++] = decoder;
    return true;
}

Decoder* DecoderRegistry::process(const AnalysisResult& frame) {
    for (size_t i = 0; i < _count; i++) {
        _decoders[i]->reset();

        if (_decoders[i]->detect(frame)) {
            if (_decoders[i]->decode(frame)) {
                return _decoders[i];
            }
        }
    }
    return nullptr;
}
