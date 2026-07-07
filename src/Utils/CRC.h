/**
 * @file CRC.h
 * @brief CRC / checksum utilities used by protocol decoders.
 *
 * Implements CRC-8, CRC-16, and simple XOR/sum checksums commonly
 * found in 433 MHz weather sensors.
 */
#pragma once

#include <cstdint>
#include <cstddef>

namespace CRC {

    /** CRC-8 with configurable polynomial and initial value. */
    uint8_t crc8(const uint8_t* data, size_t len,
                 uint8_t poly = 0x31, uint8_t init = 0x00);

    /** CRC-8 Dallas/Maxim (poly 0x31, init 0x00, refin/refout). */
    uint8_t crc8_dallas(const uint8_t* data, size_t len);

    /** CRC-16 CCITT (poly 0x1021, init 0xFFFF). */
    uint16_t crc16_ccitt(const uint8_t* data, size_t len);

    /** CRC-16 IBM (poly 0x8005, init 0x0000, reflected). */
    uint16_t crc16_ibm(const uint8_t* data, size_t len);

    /** Simple XOR of all bytes. */
    uint8_t xor_bytes(const uint8_t* data, size_t len);

    /** Arithmetic sum of all bytes (mod 256). */
    uint8_t sum_bytes(const uint8_t* data, size_t len);

    /** LFSR-based checksum used by some Oregon Scientific sensors. */
    uint8_t lfsr_digest8(const uint8_t* data, size_t len,
                         uint8_t gen, uint8_t key);

}  // namespace CRC
