#include "session.h"

#include <QSerialPortInfo>
#include <algorithm>
#include <cmath>

Session::Session(QObject *parent) : QObject(parent)
{
    refreshPorts();
    connect(&m_serial, &QSerialPort::readyRead, this, &Session::readSerial);
    connect(&m_serial, &QSerialPort::errorOccurred, this, &Session::serialError);
    connect(&m_timer, &QTimer::timeout, this, &Session::tick);
    m_timer.setTimerType(Qt::PreciseTimer);
    m_publishClock.start();
    m_traceClock.start();
    m_timer.start(10);
}

QString Session::calibration() const
{
    switch (m_attitude.calibrationState()) {
    case CalibrationState::Idle: return {};
    case CalibrationState::Collecting: return tr("校准中，请保持模块大致静止");
    case CalibrationState::Complete: return tr("陀螺仪零偏已校准");
    case CalibrationState::Moving: return tr("检测到明显移动，稳定后会自动重试");
    }
    return {};
}

QString Session::boardAttitude() const
{
    if (!m_boardAttitude) {
        return tr("板端姿态 · 等待数据");
    }
    const auto angles = m_boardAttitude->angles;
    return tr("板端姿态 · 横滚 %1°  俯仰 %2°  航向 %3°")
        .arg(angles.x(), 0, 'f', 1).arg(angles.y(), 0, 'f', 1).arg(angles.z(), 0, 'f', 1);
}

bool Session::poseValid() const
{
    return usingBoardAttitude() ? m_boardAttitude.has_value() : valid();
}

QVector3D Session::angles() const
{
    if (usingBoardAttitude()) {
        return m_boardAttitude ? m_boardAttitude->angles : QVector3D{};
    }
    return m_attitude.angles();
}

QQuaternion Session::droneRotation() const
{
    // Sensor X forward, Y left, Z up maps to Quick 3D -Z, -X, +Y.
    const auto basis = QQuaternion::fromAxes({0, 0, -1}, {-1, 0, 0}, {0, 1, 0});
    const auto orientation = usingBoardAttitude() ? (m_boardAttitude ? m_boardAttitude->rotation : QQuaternion{})
                                                  : m_attitude.orientation();
    return basis * orientation * basis.conjugated();
}

QVariantList Session::trace() const
{
    QVariantList list;
    list.reserve(qsizetype(m_history.size()));
    for (const auto &point : m_history) {
        const float secondsAgo = float(m_timeMs - point.timeMs) / 1000;
        list.append(QVariant::fromValue(QVariantList{secondsAgo, point.accel, point.gyro}));
    }
    return list;
}

int Session::gyroLimit() const
{
    float peak = 0;
    for (const auto &point : m_history) {
        peak = std::max({peak, std::abs(point.gyro.x()), std::abs(point.gyro.y()), std::abs(point.gyro.z())});
    }
    for (const int limit : {50, 100, 200, 500}) {
        if (peak <= limit) {
            return limit;
        }
    }
    return 500;
}

void Session::refreshPorts()
{
    QStringList ports;
    for (const auto &port : QSerialPortInfo::availablePorts()) {
        ports.append(port.systemLocation());
    }
    ports.removeDuplicates();
    ports.sort();
    m_ports = ports;
    emit portsChanged();
}

void Session::resetSamples()
{
    m_valid = false;
    m_sample = {};
    m_previous.reset();
    m_boardAttitude.reset();
    m_lastSampleClock.invalidate();
    m_attitude.reset();
    m_resumeAttitude = false;
    m_history.clear();
    m_timeMs = 0;
    m_poseDirty = m_traceDirty = false;
    emit poseChanged();
    emit traceChanged();
}

void Session::start(const QString &source, const QString &status)
{
    stopRecording();
    m_source = source;
    m_status = status;
    m_serial.close();
    m_replay.close();
    m_replayNext.reset();
    m_decoder.reset();
    m_dropped = m_rejected = 0;
    m_error.clear();
    resetSamples();
    m_sourceClock.restart();
}

void Session::startSerial(const QString &port)
{
    start("serial", tr("等待传感器数据"));
    m_serial.setPortName(port);
    m_serial.setBaudRate(QSerialPort::Baud115200);
    m_serial.setDataBits(QSerialPort::Data8);
    m_serial.setParity(QSerialPort::NoParity);
    m_serial.setStopBits(QSerialPort::OneStop);
    m_serial.setFlowControl(QSerialPort::NoFlowControl);
    if (!m_serial.open(QIODevice::ReadOnly)) {
        m_status = tr("串口打开失败");
        m_error = m_serial.errorString();
        m_source = "idle";
    }
    emit changed();
}

void Session::startDemo()
{
    start("demo", tr("正在演示"));
    m_demoIndex = 0;
    advanceDemo();
    emit changed();
}

void Session::startReplay(const QUrl &file)
{
    start("replay", tr("正在回放"));
    m_replayDue = 0;
    m_replay.setFileName(file.toLocalFile());
    if (!m_replay.open(QIODevice::ReadOnly)) {
        m_error = m_replay.errorString();
    } else if (m_replay.readLine(128).trimmed() != QByteArray(ImuSample::csvHeader).trimmed()) {
        m_error = tr("CSV 表头不匹配");
    } else if (!readReplaySample() && m_error.isEmpty()) {
        m_error = tr("CSV 中没有采样");
    }
    if (!m_error.isEmpty()) {
        m_source = "idle";
        m_status = tr("回放失败");
        m_replay.close();
    } else {
        m_sourceClock.restart();
        advanceReplay();
    }
    emit changed();
}

void Session::stop()
{
    start("idle", tr("请选择数据来源"));
    emit changed();
}

void Session::startRecording(const QUrl &file)
{
    if ((m_source != "serial" && m_source != "demo") || recording()) {
        return;
    }
    m_error.clear();
    m_recording.setFileName(file.toLocalFile());
    if (!m_recording.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
        m_recording.write(ImuSample::csvHeader) != qint64(sizeof(ImuSample::csvHeader) - 1)) {
        m_error = m_recording.errorString();
        m_recording.close();
    }
    emit changed();
}

void Session::stopRecording()
{
    if (recording()) {
        if (!m_recording.flush()) {
            m_error = m_recording.errorString();
        }
        m_recording.close();
        emit changed();
    }
}

void Session::selectBoardAttitude(bool useBoard)
{
    if (m_source != "serial" || m_useBoardAttitude == useBoard) {
        return;
    }
    m_useBoardAttitude = useBoard;
    // Reinitialize tilt from the newest sample while retaining the host's gyro bias and yaw reference.
    if (!useBoard) {
        m_resumeAttitude = true;
        if (valid()) {
            m_attitude.update(m_sample, true);
            m_resumeAttitude = false;
        }
    }
    emit poseChanged();
    emit changed();
}

void Session::startCalibration()
{
    if (valid() && !usingBoardAttitude()) {
        m_attitude.startCalibration();
        emit changed();
    }
}

void Session::zeroHeading()
{
    if (valid() && !usingBoardAttitude()) {
        m_attitude.zeroHeading();
        emit poseChanged();
        emit changed();
    }
}

void Session::accept(const ImuSample &sample)
{
    if (m_previous) {
        const quint32 sequenceDelta = sample.sequence - m_previous->sequence;
        const quint32 timeDelta = sample.timeMs - m_previous->timeMs;
        if (sequenceDelta == 0 && timeDelta == 0) {
            return;
        }
        if (sequenceDelta > 0x7fffffffu || timeDelta > 0x7fffffffu) {
            resetSamples();
        } else {
            if (sequenceDelta > 1) {
                m_dropped += sequenceDelta - 1;
            }
            m_timeMs += timeDelta;
        }
    }
    if (recording()) {
        const auto line = sample.csvRow();
        if (m_recording.write(line) != line.size()) {
            m_error = m_recording.errorString();
            m_recording.close();
        }
    }
    if (!usingBoardAttitude()) {
        if (m_source == "serial" && m_attitude.calibrationState() == CalibrationState::Idle) {
            m_attitude.startCalibration();
        }
        m_attitude.update(sample, m_resumeAttitude);
        m_resumeAttitude = false;
        m_poseDirty = true;
    }
    m_sample = sample;
    m_previous = sample;
    m_valid = true;
    m_lastSampleClock.restart();
    if (m_source == "serial") {
        m_status = tr("正在接收");
    }
    m_history.push_back({m_timeMs, accel(), gyro()});
    m_traceDirty = true;
    while (m_history.size() > 1001 || m_timeMs - m_history.front().timeMs > 10000) {
        m_history.pop_front();
    }
    m_dirty = true;
}

void Session::handleStatus(BoardStatus status)
{
    if (status == BoardStatus::Boot) {
        resetSamples();
        m_status = tr("开发板启动，等待数据");
    } else {
        m_valid = false;
        m_boardAttitude.reset();
        m_poseDirty = true;
        m_status = status == BoardStatus::SensorMissing ? tr("未找到 MPU6050") : tr("采集失败，正在重试");
    }
    m_dirty = true;
}

void Session::readSerial()
{
    if (m_source != "serial") {
        return;
    }
    const auto batch = m_decoder.feed(m_serial.readAll());
    m_rejected += batch.badFrames;
    m_dirty |= batch.badFrames != 0;
    for (const auto &frame : batch.frames) {
        if (const auto *sample = std::get_if<ImuSample>(&frame)) {
            accept(*sample);
        } else if (const auto *attitude = std::get_if<BoardAttitude>(&frame)) {
            m_boardAttitude = *attitude;
            m_boardAttitudeClock.restart();
            m_poseDirty |= usingBoardAttitude();
            m_dirty = true;
        } else {
            handleStatus(std::get<BoardStatus>(frame));
        }
    }
    publishPose();
}

void Session::serialError(QSerialPort::SerialPortError error)
{
    if (error == QSerialPort::NoError || m_source != "serial" || !m_serial.isOpen()) {
        return;
    }
    m_error = m_serial.errorString();
    m_source = "idle";
    m_status = tr("串口已断开");
    m_valid = false;
    m_boardAttitude.reset();
    m_serial.close();
    stopRecording();
    emit poseChanged();
    emit changed();
}

void Session::advanceDemo()
{
    const auto elapsed = m_sourceClock.elapsed();
    for (int i = 0; i < 128 && qint64(m_demoIndex) * 10 <= elapsed; ++i) {
        accept(demoSample(m_demoIndex++));
    }
}

bool Session::readReplaySample()
{
    m_replayNext.reset();
    if (m_replay.atEnd()) {
        return false;
    }
    m_replayNext = ImuSample::fromCsv(m_replay.readLine(128));
    if (!m_replayNext) {
        m_error = tr("CSV 数据行无效");
        return false;
    }
    if (m_previous) {
        const quint32 delta = m_replayNext->timeMs - m_previous->timeMs;
        // A backwards jump marks a new board session inside the same CSV.
        m_replayDue += delta <= 0x7fffffffu ? delta : 10;
    }
    return true;
}

void Session::advanceReplay()
{
    for (int i = 0; m_replayNext && m_replayDue <= quint64(m_sourceClock.elapsed()) && i < 128; ++i) {
        accept(*m_replayNext);
        if (!readReplaySample()) {
            m_replay.close();
            m_source = "idle";
            m_status = m_error.isEmpty() ? tr("回放完成") : tr("回放失败");
        }
    }
}

void Session::publishPose()
{
    if (m_poseDirty) {
        m_poseDirty = false;
        emit poseChanged();
    }
}

void Session::tick()
{
    if (m_source == "demo") {
        advanceDemo();
    } else if (m_source == "replay") {
        advanceReplay();
    } else if (m_source == "serial" && m_valid && m_lastSampleClock.elapsed() > 500) {
        m_valid = false;
        m_status = tr("传感器数据超时");
        m_dirty = true;
    }
    if (m_boardAttitude && m_boardAttitudeClock.elapsed() > 250) {
        m_boardAttitude.reset();
        m_poseDirty = true;
        m_dirty = true;
    }
    publishPose();
    if (m_traceDirty && m_traceClock.elapsed() >= 100) {
        m_traceDirty = false;
        m_traceClock.restart();
        emit traceChanged();
    }
    if (m_dirty && m_publishClock.elapsed() >= 33) {
        m_dirty = false;
        m_publishClock.restart();
        emit changed();
    }
}
