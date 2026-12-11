#pragma once

#include <cstdint>     
#include <cstddef>     
#include <string>

// CRC32 (标准 IEEE 802.3 多项式 0xEDB88320)
inline uint32_t Crc32(const char* data, size_t len) {
    uint32_t crc = 0xFFFFFFFF;
    for (size_t i = 0; i < len; ++i) {
        crc ^= static_cast<uint8_t>(data[i]);
        for (int j = 0; j < 8; ++j)
            crc = (crc & 1) ? ((crc >> 1) ^ 0xEDB88320) : (crc >> 1);
    }
    return crc ^ 0xFFFFFFFF;   
}


inline uint32_t Crc32(const std::string& s) {
    return Crc32(s.data(), s.size());
}
