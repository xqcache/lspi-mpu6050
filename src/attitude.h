#ifndef LSPI_ATTITUDE_H
#define LSPI_ATTITUDE_H

#include "gyro_calibration.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float w, x, y, z;
} AttitudeQuaternion;

typedef struct {
    float roll, pitch, yaw;
} AttitudeEuler;

typedef struct {
    AttitudeQuaternion rotation; // Body to world, X forward, Y left, Z up.
    AttitudeEuler euler_deg;
    AttitudeVector gyro_bias_dps;
    GyroTracking gyro_tracking;
    uint32_t last_time_ms;
    bool has_time;
    bool valid;
} AttitudeFilter;

void attitude_reset(AttitudeFilter *filter);
bool attitude_update(AttitudeFilter *filter, uint32_t time_ms, AttitudeVector accel_g, AttitudeVector gyro_dps);
AttitudeEuler attitude_euler_degrees(AttitudeQuaternion rotation);

#ifdef __cplusplus
}
#endif
#endif
