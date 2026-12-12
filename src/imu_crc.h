#ifndef IMU_CRC_H
#define IMU_CRC_H
#include <stddef.h>
#include <stdint.h>

static inline uint32_t imu_crc32(const char *data, size_t size)
{
    uint32_t crc = UINT32_MAX;
    for (size_t i = 0; i < size; ++i) {
        crc ^= (uint8_t)data[i];
        for (unsigned bit = 0; bit < 8; ++bit) {
            const uint32_t polynomial = (crc & 1u) ? 0xedb88320u : 0u;
            crc = (crc >> 1) ^ polynomial;
        }
    }
    return crc ^ UINT32_MAX;
}
#endif
