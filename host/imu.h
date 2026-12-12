#pragma once

#include "../src/gyro_calibration.h"

#include <QByteArray>
#include <QQuaternion>
#include <QVector3D>
#include <array>
#include <optional>
#include <variant>

struct ImuSample {
    quint32 sequence = 0;
    quint32 timeMs = 0;
    std::array<qint16, 3> accel{};
    std::array<qint16, 3> gyro{};
    qint16 temperature = 0;

    QVector3D acceleration() const;
    QVector3D angularRate() const;
    double degreesCelsius() const;
    QByteArray csvRow() const;
    static std::optional<ImuSample> fromCsv(QByteArrayView line);
    static constexpr char csvHeader[] = "sequence,time_ms,ax,ay,az,gx,gy,gz,temp_raw\n";
};

struct BoardAttitude {
    quint32 sequence;
    quint32 timeMs;
    QQuaternion rotation;
    QVector3D angles;
};

enum class BoardStatus { Boot, SensorMissing, ReadError };
using ImuFrame = std::variant<ImuSample, BoardAttitude, BoardStatus>;
struct SerialBatch {
    QList<ImuFrame> frames;
    int badFrames = 0;
};

class ImuStream {
public:
    SerialBatch feed(QByteArrayView bytes);
    void reset();

private:
    QByteArray m_line;
    bool m_discarding = false;
};

enum class CalibrationState { Idle, Collecting, Complete, Moving };

class Attitude {
public:
    void reset();
    void update(const ImuSample &sample, bool resume = false);
    void startCalibration();
    void zeroHeading();

    QQuaternion orientation() const;
    QVector3D angles() const;
    CalibrationState calibrationState() const { return m_calibration; }

private:
    void calibrate(const QVector3D &acceleration, const QVector3D &rate);

    QQuaternion m_orientation;
    AttitudeVector m_bias{};
    GyroTracking m_gyroTracking{};
    std::optional<quint32> m_previousTime;
    float m_headingOffset = 0;
    CalibrationState m_calibration = CalibrationState::Idle;
};

ImuSample demoSample(quint32 index);
