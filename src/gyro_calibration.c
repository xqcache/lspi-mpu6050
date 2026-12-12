#include "gyro_calibration.h"
#include <math.h>

enum { samples_per_window = 200 };

static AttitudeVector subtract(AttitudeVector a, AttitudeVector b)
{
    return (AttitudeVector){a.x - b.x, a.y - b.y, a.z - b.z};
}

static float dot(AttitudeVector a, AttitudeVector b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static void accumulate(AttitudeVector sample, float weight, AttitudeVector *mean, float *variation)
{
    // Welford's update, summed across axes. A stable nonzero bias does not increase variance.
    const AttitudeVector delta = subtract(sample, *mean);
    mean->x += delta.x * weight;
    mean->y += delta.y * weight;
    mean->z += delta.z * weight;
    *variation += dot(delta, subtract(sample, *mean));
}

void gyro_window_reset(GyroWindow *window)
{
    *window = (GyroWindow){0};
}

GyroCalibrationResult gyro_calibration_push(GyroWindow *window, AttitudeVector accel, AttitudeVector gyro)
{
    const float gravity_squared = dot(accel, accel);
    if (gravity_squared < 0.8f * 0.8f || gravity_squared > 1.2f * 1.2f ||
        fabsf(gyro.x) > 25.0f || fabsf(gyro.y) > 25.0f || fabsf(gyro.z) > 25.0f) {
        gyro_window_reset(window);
        return GYRO_CALIBRATION_MOVING;
    }

    const unsigned samples = ++window->samples;
    const float weight = 1.0f / samples;
    accumulate(accel, weight, &window->accel_mean, &window->accel_variation);
    accumulate(gyro, weight, &window->gyro_mean, &window->gyro_variation);

    // Once a window has exceeded its total motion budget it cannot qualify.
    if (window->accel_variation > samples_per_window * 0.055f * 0.055f ||
        window->gyro_variation > samples_per_window * 2.6f * 2.6f) {
        gyro_window_reset(window);
        return GYRO_CALIBRATION_MOVING;
    }
    return samples == samples_per_window ? GYRO_CALIBRATION_READY : GYRO_CALIBRATION_COLLECTING;
}

bool gyro_bias_follow(GyroTracking *tracking, AttitudeVector accel, AttitudeVector gyro, AttitudeVector *bias)
{
    const AttitudeVector residual = subtract(gyro, *bias);
    if (dot(residual, residual) > 2.3f * 2.3f) {
        *tracking = (GyroTracking){0};
        return false;
    }

    if (tracking->stationary) {
        const AttitudeVector accel_delta = subtract(accel, tracking->reference_accel);
        const AttitudeVector rate_delta = subtract(residual, tracking->recent_rate);
        tracking->recent_rate.x += 0.10f * rate_delta.x;
        tracking->recent_rate.y += 0.10f * rate_delta.y;
        tracking->recent_rate.z += 0.10f * rate_delta.z;
        if (dot(accel_delta, accel_delta) > 0.075f * 0.075f ||
            dot(tracking->recent_rate, tracking->recent_rate) > 1.10f * 1.10f) {
            *tracking = (GyroTracking){0};
            return false;
        }
    }

    GyroWindow *window = &tracking->window;
    switch (gyro_calibration_push(window, accel, gyro)) {
    case GYRO_CALIBRATION_MOVING:
        *tracking = (GyroTracking){0};
        break;
    case GYRO_CALIBRATION_COLLECTING:
        break;
    case GYRO_CALIBRATION_READY: {
        const AttitudeVector correction = subtract(window->gyro_mean, *bias);
        // The hold requires a quieter window than startup calibration.
        const float accel_limit = tracking->stationary ? 0.035f : 0.028f;
        const float gyro_limit = tracking->stationary ? 1.6f : 1.25f;
        const bool stationary = window->accel_variation <= samples_per_window * accel_limit * accel_limit &&
                                window->gyro_variation <= samples_per_window * gyro_limit * gyro_limit &&
                                dot(correction, correction) <= 0.85f * 0.85f;
        if (stationary) {
            if (!tracking->stationary) {
                tracking->reference_accel = window->accel_mean;
                tracking->recent_rate = (AttitudeVector){0};
            }
            bias->x += correction.x * 0.5f;
            bias->y += correction.y * 0.5f;
            bias->z += correction.z * 0.5f;
        }
        tracking->stationary = stationary;
        gyro_window_reset(window);
        break;
    }
    }
    return tracking->stationary;
}
