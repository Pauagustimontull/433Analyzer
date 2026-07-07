/**
 * @file CRC.cpp
 * @brief CRC / checksum implementations.
 */

#include "CRC.h"

namespace CRC {

uint8_t crc8(const uint8_t* data, size_t len, uint8_t poly, uint8_t init) {
    uint8_t crc = init;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int j = 0; j < 8; j++) {
            if (crc & 0x80) {
                crc = (crc << 1) ^ poly;
            } else {
                crc <<= 1;
            }
        }
    }
    return crc;
}

uint8_t crc8_dallas(const uint8_t* data, size_t len) {
    uint8_t crc = 0x00;
    for (size_t i = 0; i < len; i++) {
        uint8_t b = data[i];
        for (int j = 0; j < 8; j++) {
            uint8_t mix = (crc ^ b) & 0x01;
            crc >>= 1;
            if (mix) crc ^= 0x8C;   // Reflected 0x31
            b >>= 1;
        }
    }
    return crc;
}

uint16_t crc16_ccitt(const uint8_t* data, size_t len) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint16_t)data[i] << 8;
        for (int j = 0; j < 8; j++) {
            if (crc & 0x8000) {
                crc = (crc << 1) ^ 0x1021;
            } else {
                crc <<= 1;
            }
        }
    }
    return crc;
}

uint16_t crc16_ibm(const uint8_t* data, size_t len) {
    uint16_t crc = 0x0000;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int j = 0; j < 8; j++) {
            if (crc & 0x0001) {
                crc = (crc >> 1) ^ 0xA001;   // Reflected 0x8005
            } else {
                crc >>= 1;
            }
        }
    }
    return crc;
}

uint8_t xor_bytes(const uint8_t* data, size_t len) {
    uint8_t result = 0;
    for (size_t i = 0; i < len; i++) {
        result ^= data[i];
    }
    return result;
}

uint8_t sum_bytes(const uint8_t* data, size_t len) {
    uint8_t result = 0;
    for (size_t i = 0; i < len; i++) {
        result += data[i];
    }
    return result;
}

uint8_t lfsr_digest8(const uint8_t* data, size_t len,
                     uint8_t gen, uint8_t key) {
    uint8_t sum = 0;
    for (size_t i = 0; i < len; i++) {
        uint8_t b = key ^ data[i];
        for (int j = 0; j < 8; j++) {
            if (b & 0x80) sum ^= key;
            key = (key & 0x80) ? (key << 1) ^ gen : (key << 1);
            b <<= 1;
        }
    }
    return sum;
}

}  // namespace CRC
