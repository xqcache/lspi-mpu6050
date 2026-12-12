#include "attitude.h"
#include <math.h>

static const float radians_per_degree = 0.017453292519943295f;
static const float gravity_tolerance = 0.20f;
static const float correction_gain_per_second = 2.2f;
enum { maximum_gap_ms = 50 };

static AttitudeVector subtract(AttitudeVector a, AttitudeVector b)
{
    return (AttitudeVector){a.x - b.x, a.y - b.y, a.z - b.z};
}

static float length(AttitudeVector vector)
{
    return sqrtf(vector.x * vector.x + vector.y * vector.y + vector.z * vector.z);
}

void attitude_reset(AttitudeFilter *filter)
{
    *filter = (AttitudeFilter){.rotation = {.w = 1.0f}};
}

static void calibrate(AttitudeFilter *filter, AttitudeVector accel, AttitudeVector gyro)
{
    GyroWindow *window = &filter->gyro_tracking.window;
    if (gyro_calibration_push(window, accel, gyro) != GYRO_CALIBRATION_READY) {
        return;
    }

    filter->gyro_bias_dps = window->gyro_mean;
    const AttitudeVector gravity = window->accel_mean;
    gyro_window_reset(window);
    const float half_roll = 0.5f * atan2f(gravity.y, gravity.z);
    const float half_pitch = 0.5f * atan2f(-gravity.x, hypotf(gravity.y, gravity.z));
    const float cr = cosf(half_roll);
    const float sr = sinf(half_roll);
    const float cp = cosf(half_pitch);
    const float sp = sinf(half_pitch);
    filter->rotation = (AttitudeQuaternion){cp * cr, cp * sr, sp * cr, -sp * sr};
    filter->euler_deg = attitude_euler_degrees(filter->rotation);
    filter->valid = true;
}

bool attitude_update(AttitudeFilter *filter, uint32_t time_ms, AttitudeVector accel, AttitudeVector gyro)
{
    const uint32_t elapsed = filter->has_time ? time_ms - filter->last_time_ms : 0;
    if (filter->has_time && elapsed == 0) {
        return filter->valid;
    }
    if (elapsed > maximum_gap_ms) {
        attitude_reset(filter);
    }
    filter->last_time_ms = time_ms;
    filter->has_time = true;

    if (!filter->valid) {
        calibrate(filter, accel, gyro);
        return filter->valid;
    }

    const float gravity = length(accel);
    const bool stationary = gyro_bias_follow(&filter->gyro_tracking, accel, gyro, &filter->gyro_bias_dps);
    AttitudeVector omega = stationary ? (AttitudeVector){0} : subtract(gyro, filter->gyro_bias_dps);
    omega.x *= radians_per_degree;
    omega.y *= radians_per_degree;
    omega.z *= radians_per_degree;

    const AttitudeQuaternion q = filter->rotation;
    const float error = fabsf(gravity - 1.0f);
    if (error < gravity_tolerance) {
        // Expected world-up vector in the body frame. Gravity gives no yaw reference.
        const AttitudeVector up = {
            2.0f * (q.x * q.z - q.w * q.y),
            2.0f * (q.y * q.z + q.w * q.x),
            1.0f - 2.0f * (q.x * q.x + q.y * q.y)
        };
        const float gain = correction_gain_per_second * (1.0f - error / gravity_tolerance) / gravity;
        omega.x += gain * (accel.y * up.z - accel.z * up.y);
        omega.y += gain * (accel.z * up.x - accel.x * up.z);
        omega.z += gain * (accel.x * up.y - accel.y * up.x);
    }

    const float half_dt = 0.0005f * elapsed;
    AttitudeQuaternion next = {
        q.w - half_dt * (q.x * omega.x + q.y * omega.y + q.z * omega.z),
        q.x + half_dt * (q.w * omega.x + q.y * omega.z - q.z * omega.y),
        q.y + half_dt * (q.w * omega.y + q.z * omega.x - q.x * omega.z),
        q.z + half_dt * (q.w * omega.z + q.x * omega.y - q.y * omega.x)
    };
    const float norm = sqrtf(next.w * next.w + next.x * next.x + next.y * next.y + next.z * next.z);
    next = (AttitudeQuaternion){next.w / norm, next.x / norm, next.y / norm, next.z / norm};
    AttitudeEuler angles = attitude_euler_degrees(next);
    if (stationary && fabsf(filter->euler_deg.pitch) < 89.0f && fabsf(angles.pitch) < 89.0f) {
        // Restore heading about world Z after allowing gravity to settle roll and pitch.
        const float half_yaw_delta = 0.5f * radians_per_degree * (filter->euler_deg.yaw - angles.yaw);
        const float c = cosf(half_yaw_delta);
        const float s = sinf(half_yaw_delta);
        next = (AttitudeQuaternion){c * next.w - s * next.z, c * next.x - s * next.y,
                                    c * next.y + s * next.x, c * next.z + s * next.w};
        angles.yaw = filter->euler_deg.yaw;
    }
    filter->rotation = next;
    filter->euler_deg = angles;
    return true;
}

AttitudeEuler attitude_euler_degrees(AttitudeQuaternion q)
{
    const float sin_pitch = 2.0f * (q.w * q.y - q.z * q.x);
    return (AttitudeEuler){
        atan2f(2.0f * (q.w * q.x + q.y * q.z), 1.0f - 2.0f * (q.x * q.x + q.y * q.y)) / radians_per_degree,
        asinf(fmaxf(-1.0f, fminf(1.0f, sin_pitch))) / radians_per_degree,
        atan2f(2.0f * (q.w * q.z + q.x * q.y), 1.0f - 2.0f * (q.y * q.y + q.z * q.z)) / radians_per_degree
    };
}
