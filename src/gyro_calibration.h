#ifndef LSPI_GYRO_CALIBRATION_H
#define LSPI_GYRO_CALIBRATION_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float x, y, z;
} AttitudeVector;

typedef struct {
    AttitudeVector accel_mean;
    AttitudeVector gyro_mean;
    float accel_variation;
    float gyro_variation;
    unsigned samples;
} GyroWindow;

typedef struct {
    GyroWindow window;
    AttitudeVector reference_accel;
    AttitudeVector recent_rate;
    bool stationary;
} GyroTracking;

typedef enum {
    GYRO_CALIBRATION_COLLECTING,
    GYRO_CALIBRATION_MOVING,
    GYRO_CALIBRATION_READY
} GyroCalibrationResult;

void gyro_window_reset(GyroWindow *window);
GyroCalibrationResult gyro_calibration_push(GyroWindow *window, AttitudeVector accel_g,
                                            AttitudeVector gyro_dps);
bool gyro_bias_follow(GyroTracking *tracking, AttitudeVector accel_g, AttitudeVector gyro_dps,
                      AttitudeVector *bias_dps);

#ifdef __cplusplus
}
#endif
#endif
