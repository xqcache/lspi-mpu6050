#include "imu.h"
#include "../src/imu_crc.h"
#include "../src/imu_wire.h"
#include <QtEndian>

#include <QtMath>
#include <algorithm>
#include <charconv>
#include <cmath>

namespace {
const QVector3D up(0, 0, 1);

template<typename T>
bool parseInteger(QByteArrayView field, T &value, int base = 10)
{
    if (field.isEmpty()) {
        return false;
    }
    const auto result = std::from_chars(field.begin(), field.end(), value, base);
    return result.ec == std::errc{} && result.ptr == field.end();
}

std::optional<ImuSample> parseSample(QByteArrayView body, char delimiter)
{
    ImuSample sample;
    const std::array<qint16 *, 7> channels = {
        &sample.accel[0], &sample.accel[1], &sample.accel[2],
        &sample.gyro[0], &sample.gyro[1], &sample.gyro[2], &sample.temperature
    };
    qsizetype offset = 0;
    for (int field = 0; field < 9; ++field) {
        const auto separator = body.indexOf(delimiter, offset);
        if ((field == 8) != (separator == -1)) {
            return std::nullopt;
        }
        const auto value = separator == -1 ? body.sliced(offset) : body.sliced(offset, separator - offset);
        const bool valid = field == 0 ? parseInteger(value, sample.sequence)
                         : field == 1 ? parseInteger(value, sample.timeMs)
                                      : parseInteger(value, *channels[field - 2]);
        if (!valid) {
            return std::nullopt;
        }
        offset = separator + 1;
    }
    return sample;
}

bool validateAttitude(BoardAttitude &attitude)
{
    const auto angles = attitude.angles;
    if (std::abs(attitude.rotation.lengthSquared() - 1.0f) > 0.001f ||
        std::abs(angles.x()) > 180 || std::abs(angles.y()) > 90 || std::abs(angles.z()) > 180) {
        return false;
    }
    attitude.rotation.normalize();
    return true;
}

std::optional<BoardAttitude> parseAttitude(QByteArrayView body)
{
    const auto fields = body.toByteArray().split('\t');
    if (fields.size() != 9) {
        return std::nullopt;
    }
    BoardAttitude attitude{};
    std::array<int, 7> values{};
    if (!parseInteger(fields[0], attitude.sequence) || !parseInteger(fields[1], attitude.timeMs)) {
        return std::nullopt;
    }
    for (size_t i = 0; i < values.size(); ++i) {
        if (!parseInteger(fields[qsizetype(i) + 2], values[i])) {
            return std::nullopt;
        }
    }
    attitude.rotation = QQuaternion(values[0] / 100000.0f, values[1] / 100000.0f,
                                    values[2] / 100000.0f, values[3] / 100000.0f);
    attitude.angles = QVector3D(values[4], values[5], values[6]) / 100.0f;
    return validateAttitude(attitude) ? std::optional<BoardAttitude>{attitude} : std::nullopt;
}

bool parseCombined(QByteArrayView text, QList<ImuFrame> &frames)
{
    const auto decoded = QByteArray::fromBase64Encoding(text.toByteArray(), QByteArray::AbortOnBase64DecodingErrors);
    if (!decoded || (decoded.decoded.size() != IMU_WIRE_RAW_SIZE && decoded.decoded.size() != IMU_WIRE_FULL_SIZE)) {
        return false;
    }
    const auto *data = decoded.decoded.constData();
    const auto readSigned = [data](int offset) { return qFromLittleEndian<qint16>(data + offset); };
    ImuSample sample;
    sample.sequence = qFromLittleEndian<quint32>(data + IMU_WIRE_SEQUENCE);
    sample.timeMs = qFromLittleEndian<quint32>(data + IMU_WIRE_TIME_MS);
    for (int i = 0; i < 3; ++i) {
        sample.accel[i] = readSigned(IMU_WIRE_ACCEL + 2 * i);
        sample.gyro[i] = readSigned(IMU_WIRE_GYRO + 2 * i);
    }
    sample.temperature = readSigned(IMU_WIRE_TEMPERATURE);

    if (decoded.decoded.size() == IMU_WIRE_FULL_SIZE) {
        const auto readQuaternion = [readSigned](int component) {
            return readSigned(IMU_WIRE_QUATERNION + 2 * component) / float(IMU_WIRE_QUATERNION_SCALE);
        };
        BoardAttitude attitude{
            sample.sequence, sample.timeMs,
            QQuaternion(readQuaternion(0), readQuaternion(1), readQuaternion(2), readQuaternion(3)),
            QVector3D(readSigned(IMU_WIRE_ANGLES), readSigned(IMU_WIRE_ANGLES + 2),
                      readSigned(IMU_WIRE_ANGLES + 4)) / IMU_WIRE_ANGLE_SCALE
        };
        if (!validateAttitude(attitude)) {
            return false;
        }
        frames.append(sample);
        frames.append(attitude);
    } else {
        frames.append(sample);
    }
    return true;
}

bool parseFrame(QByteArrayView line, QList<ImuFrame> &frames)
{
    const auto separator = line.lastIndexOf('*');
    if (separator < 0 || line.size() - separator != 9) {
        return false;
    }
    quint32 expected;
    const auto body = line.first(separator);
    if (!parseInteger(line.sliced(separator + 1), expected, 16) ||
        expected != imu_crc32(body.data(), static_cast<size_t>(body.size()))) {
        return false;
    }
    if (body.startsWith("IMU2\t")) {
        return parseCombined(body.sliced(5), frames);
    }
    if (body.startsWith("IMU1\t")) {
        if (const auto sample = parseSample(body.sliced(5), '\t')) {
            frames.append(*sample);
            return true;
        }
        return false;
    }
    if (body.startsWith("IMU1A\t")) {
        if (const auto attitude = parseAttitude(body.sliced(6))) {
            frames.append(*attitude);
            return true;
        }
        return false;
    }
    if (body == "IMU1S\tboot") {
        frames.append(BoardStatus::Boot);
    } else if (body == "IMU1S\tsensor_missing") {
        frames.append(BoardStatus::SensorMissing);
    } else if (body == "IMU1S\tread_error") {
        frames.append(BoardStatus::ReadError);
    } else {
        return false;
    }
    return true;
}

float heading(const QQuaternion &orientation)
{
    const auto forward = orientation.rotatedVector({1, 0, 0});
    return qRadiansToDegrees(std::atan2(forward.y(), forward.x()));
}

QQuaternion rotation(const QVector3D &axis, float degrees)
{
    return QQuaternion::fromAxisAndAngle(axis, degrees);
}

QQuaternion demoOrientation(double time)
{
    return rotation(up, 35.0 * std::sin(time * 0.73)) *
           rotation({0, 1, 0}, 22.0 * std::sin(time * 1.31)) *
           rotation({1, 0, 0}, 32.0 * std::sin(time * 1.07));
}

qint16 counts(float value)
{
    return qint16(std::clamp(qRound(value), -32768, 32767));
}
}

QVector3D ImuSample::acceleration() const
{
    return QVector3D(accel[0], accel[1], accel[2]) / 16384.0f;
}

QVector3D ImuSample::angularRate() const
{
    return QVector3D(gyro[0], gyro[1], gyro[2]) / 65.5f;
}

double ImuSample::degreesCelsius() const
{
    return temperature / 340.0 + 36.53;
}

QByteArray ImuSample::csvRow() const
{
    QByteArray line = QByteArray::number(sequence);
    const auto append = [&line](auto value) {
        line += ',';
        line += QByteArray::number(value);
    };
    append(timeMs);
    for (qint16 value : accel) {
        append(value);
    }
    for (qint16 value : gyro) {
        append(value);
    }
    append(temperature);
    return line + '\n';
}

std::optional<ImuSample> ImuSample::fromCsv(QByteArrayView line)
{
    return parseSample(line.trimmed(), ',');
}

SerialBatch ImuStream::feed(QByteArrayView bytes)
{
    SerialBatch batch;
    for (char byte : bytes) {
        if (byte == '\n') {
            if (!m_discarding) {
                QByteArrayView line(m_line);
                if (line.endsWith('\r')) {
                    line.chop(1);
                }
                if (!parseFrame(line, batch.frames)) {
                    ++batch.badFrames;
                }
            }
            reset();
        } else if (!m_discarding) {
            if (m_line.size() == 127) {
                ++batch.badFrames;
                m_line.clear();
                m_discarding = true;
            } else {
                m_line.append(byte);
            }
        }
    }
    return batch;
}

void ImuStream::reset()
{
    m_line.clear();
    m_discarding = false;
}

void Attitude::reset()
{
    *this = Attitude{};
}

void Attitude::startCalibration()
{
    m_gyroTracking = {};
    m_calibration = CalibrationState::Collecting;
}

void Attitude::calibrate(const QVector3D &acceleration, const QVector3D &rate)
{
    const AttitudeVector accel{acceleration.x(), acceleration.y(), acceleration.z()};
    const AttitudeVector gyro{rate.x(), rate.y(), rate.z()};
    if (m_calibration == CalibrationState::Collecting || m_calibration == CalibrationState::Moving) {
        switch (gyro_calibration_push(&m_gyroTracking.window, accel, gyro)) {
        case GYRO_CALIBRATION_COLLECTING:
            m_calibration = CalibrationState::Collecting;
            break;
        case GYRO_CALIBRATION_MOVING:
            m_calibration = CalibrationState::Moving;
            break;
        case GYRO_CALIBRATION_READY:
            m_bias = m_gyroTracking.window.gyro_mean;
            m_gyroTracking = {};
            m_calibration = CalibrationState::Complete;
            break;
        }
    }
}

void Attitude::update(const ImuSample &sample, bool resume)
{
    const auto acceleration = sample.acceleration();
    const auto rate = sample.angularRate();
    const float gravity = acceleration.length();
    const quint32 elapsed = m_previousTime ? sample.timeMs - *m_previousTime : 0;
    const bool plausibleGravity = std::abs(gravity - 1.0f) < 0.25f;

    if (resume || !m_previousTime || elapsed > 250) {
        m_gyroTracking = {};
        if (plausibleGravity) {
            const float yaw = m_previousTime ? heading(m_orientation) : 0;
            const auto tilt = QQuaternion::rotationTo(acceleration, up);
            m_orientation = (rotation(up, yaw - heading(tilt)) * tilt).normalized();
        }
    } else if (elapsed == 0) {
        return;
    } else {
        const bool stationary = m_calibration == CalibrationState::Complete &&
            gyro_bias_follow(&m_gyroTracking, {acceleration.x(), acceleration.y(), acceleration.z()},
                            {rate.x(), rate.y(), rate.z()}, &m_bias);
        const auto previous = m_orientation;
        const float dt = elapsed / 1000.0f;
        const auto angularRate = rate - QVector3D(m_bias.x, m_bias.y, m_bias.z);
        if (!stationary && angularRate.lengthSquared() > 0) {
            m_orientation = (m_orientation * rotation(angularRate, angularRate.length() * dt)).normalized();
        }
        if (plausibleGravity) {
            const auto measuredUp = m_orientation.rotatedVector(acceleration / gravity);
            const auto correction = QQuaternion::rotationTo(measuredUp, up);
            const float weight = (1 - std::exp(-dt / 0.45f)) * (1 - std::abs(gravity - 1.0f) / 0.25f);
            m_orientation = (QQuaternion::slerp({}, correction, weight) * m_orientation).normalized();
        }
        if (stationary) {
            const QVector3D forward(1, 0, 0);
            const float nearVertical = qSin(qDegreesToRadians(89.0f));
            if (std::abs(previous.rotatedVector(forward).z()) < nearVertical &&
                std::abs(m_orientation.rotatedVector(forward).z()) < nearVertical) {
                m_orientation = (rotation(up, heading(previous) - heading(m_orientation)) * m_orientation).normalized();
            }
        }
    }
    calibrate(acceleration, rate);
    m_previousTime = sample.timeMs;
}

QQuaternion Attitude::orientation() const
{
    return (rotation(up, m_headingOffset) * m_orientation).normalized();
}

void Attitude::zeroHeading()
{
    m_headingOffset = -heading(m_orientation);
}

QVector3D Attitude::angles() const
{
    const auto q = orientation();
    const auto forward = q.rotatedVector({1, 0, 0});
    const auto left = q.rotatedVector({0, 1, 0});
    const auto normal = q.rotatedVector(up);
    return {qRadiansToDegrees(std::atan2(left.z(), normal.z())),
            qRadiansToDegrees(std::asin(std::clamp(-forward.z(), -1.0f, 1.0f))),
            heading(q)};
}

ImuSample demoSample(quint32 index)
{
    const double end = index * 0.01;
    const auto current = demoOrientation(end);
    const auto previous = demoOrientation(end - 0.01);
    const auto gravity = current.conjugated().rotatedVector(up);
    QVector3D axis;
    float angle;
    (previous.conjugated() * current).getAxisAndAngle(&axis, &angle);
    const QVector3D rate = axis * (std::remainder(angle, 360.0f) * 100.0f);
    return {index, index * 10u,
            {counts(gravity.x() * 16384), counts(gravity.y() * 16384), counts(gravity.z() * 16384)},
            {counts(rate.x() * 65.5f), counts(rate.y() * 65.5f), counts(rate.z() * 65.5f)},
            counts(-1850 + 40 * std::sin(end * 0.2))};
}
