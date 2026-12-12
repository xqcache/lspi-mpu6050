#ifndef LSPI_IMU_WIRE_H
#define LSPI_IMU_WIRE_H

// Offsets in the little-endian payload encoded in an IMU2 line.
enum {
    IMU_WIRE_SEQUENCE = 0,
    IMU_WIRE_TIME_MS = 4,
    IMU_WIRE_ACCEL = 8,
    IMU_WIRE_GYRO = 14,
    IMU_WIRE_TEMPERATURE = 20,
    IMU_WIRE_RAW_SIZE = 22,
    IMU_WIRE_QUATERNION = IMU_WIRE_RAW_SIZE,
    IMU_WIRE_ANGLES = 30,
    IMU_WIRE_FULL_SIZE = 36,
    IMU_WIRE_QUATERNION_SCALE = 32767,
    IMU_WIRE_ANGLE_SCALE = 100
};

#endif
