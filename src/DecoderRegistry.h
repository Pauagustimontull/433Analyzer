/**
 * @file DecoderRegistry.h
 * @brief Central registry of protocol decoders – static allocation only.
 *
 * All decoders are statically allocated by the caller.
 * This class holds raw pointers without ownership.
 * Zero heap allocations.
 */
#pragma once

#include "Decoder/Decoder.h"
#include "Config.h"

class DecoderRegistry {
public:
    /** Register a decoder (caller retains ownership – must be static). */
    bool add(Decoder* decoder);

    /**
     * Run all decoders against a frame.
     * @return Pointer to the decoder that matched, or nullptr.
     */
    Decoder* process(const AnalysisResult& frame);

    size_t count() const { return _count; }
    Decoder* get(size_t idx) { return (idx < _count) ? _decoders[idx] : nullptr; }

private:
    Decoder* _decoders[RF433_MAX_DECODERS] = {};
    size_t   _count = 0;
};
