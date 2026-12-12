#pragma once

#include "imu.h"

#include <QElapsedTimer>
#include <QFile>
#include <QSerialPort>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <deque>

class Session : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList ports READ ports NOTIFY portsChanged)
    Q_PROPERTY(QString source READ source NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QString calibration READ calibration NOTIFY changed)
    Q_PROPERTY(bool valid READ valid NOTIFY changed)
    Q_PROPERTY(bool poseValid READ poseValid NOTIFY changed)
    Q_PROPERTY(bool useBoardAttitude READ usingBoardAttitude NOTIFY changed)
    Q_PROPERTY(bool recording READ recording NOTIFY changed)
    Q_PROPERTY(quint64 dropped READ dropped NOTIFY changed)
    Q_PROPERTY(quint64 rejected READ rejected NOTIFY changed)
    Q_PROPERTY(QVector3D accel READ accel NOTIFY changed)
    Q_PROPERTY(QVector3D gyro READ gyro NOTIFY changed)
    Q_PROPERTY(double temperature READ temperature NOTIFY changed)
    Q_PROPERTY(QVector3D angles READ angles NOTIFY changed)
    Q_PROPERTY(QString boardAttitude READ boardAttitude NOTIFY changed)
    Q_PROPERTY(QQuaternion droneRotation READ droneRotation NOTIFY poseChanged)
    Q_PROPERTY(QVariantList trace READ trace NOTIFY traceChanged)
    Q_PROPERTY(int gyroLimit READ gyroLimit NOTIFY traceChanged)

public:
    explicit Session(QObject *parent = nullptr);

    QStringList ports() const { return m_ports; }
    QString source() const { return m_source; }
    QString status() const { return m_status; }
    QString error() const { return m_error; }
    QString calibration() const;
    bool valid() const { return m_valid; }
    bool recording() const { return m_recording.isOpen(); }
    quint64 dropped() const { return m_dropped; }
    quint64 rejected() const { return m_rejected; }
    QVector3D accel() const { return m_sample.acceleration(); }
    QVector3D gyro() const { return m_sample.angularRate(); }
    double temperature() const { return m_sample.degreesCelsius(); }
    bool usingBoardAttitude() const { return m_source == "serial" && m_useBoardAttitude; }
    bool poseValid() const;
    QVector3D angles() const;
    QString boardAttitude() const;
    QQuaternion droneRotation() const;
    QVariantList trace() const;
    int gyroLimit() const;

    Q_INVOKABLE void refreshPorts();
    Q_INVOKABLE void startSerial(const QString &port);
    Q_INVOKABLE void startDemo();
    Q_INVOKABLE void startReplay(const QUrl &file);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void startRecording(const QUrl &file);
    Q_INVOKABLE void stopRecording();
    Q_INVOKABLE void selectBoardAttitude(bool useBoard);
    Q_INVOKABLE void startCalibration();
    Q_INVOKABLE void zeroHeading();

signals:
    void portsChanged();
    void changed();
    void poseChanged();
    void traceChanged();

private:
    struct HistoryPoint {
        quint64 timeMs;
        QVector3D accel;
        QVector3D gyro;
    };

    void start(const QString &source, const QString &status);
    void resetSamples();
    void accept(const ImuSample &sample);
    void handleStatus(BoardStatus status);
    void readSerial();
    void serialError(QSerialPort::SerialPortError error);
    void publishPose();
    void tick();
    void advanceDemo();
    void advanceReplay();
    bool readReplaySample();

    QStringList m_ports;
    QString m_source = "idle";
    QString m_status = tr("请选择数据来源");
    QString m_error;
    bool m_valid = false;
    bool m_useBoardAttitude = false;
    bool m_resumeAttitude = false;
    bool m_dirty = false;
    bool m_poseDirty = false;
    bool m_traceDirty = false;
    quint64 m_dropped = 0;
    quint64 m_rejected = 0;
    quint32 m_demoIndex = 0;
    quint64 m_timeMs = 0;
    quint64 m_replayDue = 0;
    ImuSample m_sample;
    Attitude m_attitude;
    ImuStream m_decoder;
    std::optional<ImuSample> m_previous;
    std::optional<BoardAttitude> m_boardAttitude;
    std::optional<ImuSample> m_replayNext;
    std::deque<HistoryPoint> m_history;
    QElapsedTimer m_sourceClock;
    QElapsedTimer m_lastSampleClock;
    QElapsedTimer m_boardAttitudeClock;
    QElapsedTimer m_publishClock;
    QElapsedTimer m_traceClock;
    QSerialPort m_serial;
    QTimer m_timer;
    QFile m_recording;
    QFile m_replay;
};
