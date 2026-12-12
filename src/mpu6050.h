#ifndef MPU6050_H
#define MPU6050_H
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int16_t accel[3];
    int16_t gyro[3];
    int16_t temperature;
} ImuReading;

typedef enum { MPU_READY, MPU_MISSING, MPU_BUS_ERROR } MpuStatus;

uint32_t board_millis(void);
void mpu_bus_init(void);
MpuStatus mpu_init(void);
bool mpu_read(ImuReading *reading);
#endif
