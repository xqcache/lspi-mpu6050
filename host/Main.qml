pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

ApplicationWindow {
    id: window
    required property var session
    readonly property var tracePoints: session.trace
    width: 1190
    height: 780
    minimumWidth: 880
    minimumHeight: 660
    visible: true
    title: "LSPI · MPU6050"
    color: "#0e151c"

    palette.window: "#0e151c"
    palette.windowText: "#e5edf3"
    palette.base: "#101923"
    palette.text: "#e5edf3"
    palette.button: "#263849"
    palette.buttonText: "#e5edf3"
    palette.highlight: "#55d8b6"
    palette.highlightedText: "#10231e"
    palette.mid: "#385166"
    font.pixelSize: 13

    component Panel: Rectangle {
        color: "#17232e"
        border.color: "#293b4c"
        radius: 8
    }
    component PanelTitle: Label {
        color: "#e5edf3"
        font.pixelSize: 16
        font.weight: Font.DemiBold
    }
    component Reading: ColumnLayout {
        required property string caption
        required property string value
        spacing: 4
        Label { text: parent.caption; color: "#a6b9c9"; font.pixelSize: 12 }
        Label {
            text: parent.value
            color: "#e5edf3"
            font.pixelSize: 20
            font.weight: Font.DemiBold
            font.family: "Menlo"
        }
    }
    component ReadableComboBox: ComboBox {
        id: combo
        hoverEnabled: true
        delegate: ItemDelegate {
            id: row
            required property string modelData
            required property int index
            width: ListView.view.width
            text: modelData
            font.weight: combo.currentIndex === index ? Font.DemiBold : Font.Normal
            highlighted: combo.highlightedIndex === index
            hoverEnabled: combo.hoverEnabled

            contentItem: Text {
                text: row.text
                font: row.font
                color: "#edf5fa"
                elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle {
                implicitHeight: 40
                color: row.down ? "#486776"
                     : row.highlighted || row.hovered ? "#365567"
                     : combo.currentIndex === row.index ? "#233746"
                     : "transparent"
            }
        }
    }
    component ToolbarButton: Button {
        id: button
        hoverEnabled: true

        contentItem: Text {
            text: button.text
            font: button.font
            color: button.enabled ? "#e5edf3" : "#8193a3"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            implicitWidth: 100
            implicitHeight: 40
            color: !button.enabled ? "#1a2530"
                 : button.down ? "#3f5b70"
                 : button.hovered ? "#324b60"
                 : "#263849"
            border.width: button.visualFocus || !button.enabled ? 1 : 0
            border.color: button.visualFocus ? "#55d8b6" : "#2b3946"
        }
    }

    function value(number, unit, decimals) {
        return session.valid ? number.toFixed(decimals) + unit : "—"
    }

    function angle(number) {
        return session.poseValid ? number.toFixed(1) + "°" : "—"
    }

    FileDialog {
        id: replayDialog
        title: "选择采样 CSV"
        nameFilters: ["CSV (*.csv)"]
        onAccepted: window.session.startReplay(selectedFile)
    }
    FileDialog {
        id: recordDialog
        title: "保存采样 CSV"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "csv"
        nameFilters: ["CSV (*.csv)"]
        onAccepted: window.session.startRecording(selectedFile)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            Label { text: "MPU6050"; color: "#edf5fa"; font.pixelSize: 28; font.weight: Font.DemiBold }
            Label { text: "六轴姿态实验台"; color: "#a6b9c9"; font.pixelSize: 15; Layout.leftMargin: 7 }
            Item { Layout.fillWidth: true }
            Rectangle {
                implicitWidth: 8; implicitHeight: 8; radius: 4
                color: window.session.valid ? "#60debf" : "#e6b579"
            }
            Label { text: window.session.status; color: "#d9e7f0" }
        }

        Panel {
            Layout.fillWidth: true
            implicitHeight: controls.implicitHeight + 20
            RowLayout {
                id: controls
                anchors.fill: parent
                anchors.margins: 10
                spacing: 8
                ReadableComboBox {
                    id: serialPort
                    Accessible.name: "数据串口"
                    model: window.session.ports
                    onModelChanged: selectDapLink()
                    Component.onCompleted: selectDapLink()
                    function selectDapLink() {
                        currentIndex = model.findIndex(port => port.startsWith("/dev/cu.usbmodem"))
                    }
                    displayText: currentIndex >= 0 ? currentText : "选择串口"
                    Layout.preferredWidth: 192
                    Layout.minimumWidth: 126
                    Layout.fillWidth: true
                    Layout.maximumWidth: 350
                }
                ToolbarButton { text: "刷新"; onClicked: window.session.refreshPorts() }
                ToolbarButton {
                    text: "连接"
                    enabled: serialPort.currentIndex >= 0 && window.session.source !== "serial"
                    onClicked: window.session.startSerial(serialPort.currentText)
                }
                ToolbarButton { text: "离线演示"; onClicked: window.session.startDemo() }
                ToolbarButton { text: "回放 CSV"; onClicked: replayDialog.open() }
                ToolbarButton { text: "停止"; enabled: window.session.source !== "idle"; onClicked: window.session.stop() }
                Item { Layout.fillWidth: true }
                ToolbarButton {
                    text: window.session.recording ? "结束录制" : "录制 CSV"
                    enabled: window.session.source === "serial" || window.session.source === "demo"
                    onClicked: {
                        if (window.session.recording)
                            window.session.stopRecording()
                        else
                            recordDialog.open()
                    }
                }
            }
        }

        SplitView {
            orientation: Qt.Horizontal
            Layout.fillWidth: true
            Layout.fillHeight: true

            handle: Item {
                id: splitterHandle
                implicitWidth: 12

                Rectangle {
                    anchors.centerIn: parent
                    width: 3
                    height: 44
                    radius: 1.5
                    color: splitterHandle.SplitHandle.pressed ? "#79e7cc"
                         : splitterHandle.SplitHandle.hovered ? "#7f9aac" : "#3b5161"
                }
            }

            Panel {
                SplitView.fillWidth: true
                SplitView.minimumWidth: 440
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 13
                    spacing: 10
                    RowLayout {
                        PanelTitle { text: "四旋翼姿态" }
                        Item { Layout.fillWidth: true }
                        Label { text: "●"; color: "#60debf" }
                        Label { text: "机头"; color: "#a6b9c9" }
                        Label { text: "解算来源"; color: "#a6b9c9"; Layout.leftMargin: 10 }
                        ReadableComboBox {
                            Accessible.name: "解算来源"
                            model: ["上位机", "下位机"]
                            currentIndex: window.session.useBoardAttitude ? 1 : 0
                            enabled: window.session.source === "serial"
                            onActivated: index => window.session.selectBoardAttitude(index === 1)
                        }
                    }
                    DroneView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        attitude: window.session.droneRotation
                        spinning: window.session.poseValid && window.session.source !== "idle"
                        opacity: window.session.poseValid ? 1 : 0.48
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Reading { Layout.preferredWidth: 125; Layout.fillWidth: true; caption: "横滚"; value: window.angle(window.session.angles.x) }
                        Reading { Layout.preferredWidth: 125; Layout.fillWidth: true; caption: "俯仰"; value: window.angle(window.session.angles.y) }
                        Reading { Layout.preferredWidth: 125; Layout.fillWidth: true; caption: "相对航向"; value: window.angle(window.session.angles.z) }
                        Reading { Layout.preferredWidth: 125; Layout.fillWidth: true; caption: "芯片温度"; value: window.value(window.session.temperature, " °C", 1) }
                    }
                    Label {
                        Layout.fillWidth: true
                        visible: window.session.source === "serial" && !window.session.useBoardAttitude
                        text: window.session.boardAttitude
                        color: "#c1d4e1"
                        elide: Text.ElideRight
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Button { text: "静止校准"; enabled: window.session.poseValid && !window.session.useBoardAttitude; onClicked: window.session.startCalibration() }
                        Button { text: "航向归零"; enabled: window.session.poseValid && !window.session.useBoardAttitude; onClicked: window.session.zeroHeading() }
                        Label {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: window.session.useBoardAttitude && !window.session.poseValid
                                  ? "等待板端姿态，上电后请静置约两秒"
                                  : window.session.calibration || "相对航向会随时间漂移"
                            color: "#a6b9c9"
                        }
                    }
                }
            }

            Panel {
                SplitView.preferredWidth: 450
                SplitView.minimumWidth: 310
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 13
                    spacing: 6
                    RowLayout {
                        PanelTitle { text: "传感器曲线" }
                        Item { Layout.fillWidth: true }
                        Label { text: "X"; color: "#60debf" }
                        Label { text: "Y"; color: "#ecb778"; Layout.leftMargin: 6 }
                        Label { text: "Z"; color: "#93aeff"; Layout.leftMargin: 6 }
                    }
                    Label { text: "加速度  ·  g"; color: "#c1d4e1"; Layout.topMargin: 7 }
                    Label {
                        font.family: "Menlo"
                        text: window.value(window.session.accel.x, "", 2) + "   " +
                              window.value(window.session.accel.y, "", 2) + "   " +
                              window.value(window.session.accel.z, "", 2)
                    }
                    TracePlot {
                        Layout.fillWidth: true; Layout.fillHeight: true
                        points: window.tracePoints; column: 1; limit: 2
                    }
                    Label { text: "角速度  ·  °/s"; color: "#c1d4e1" }
                    Label {
                        font.family: "Menlo"
                        text: window.value(window.session.gyro.x, "", 1) + "   " +
                              window.value(window.session.gyro.y, "", 1) + "   " +
                              window.value(window.session.gyro.z, "", 1)
                    }
                    TracePlot {
                        Layout.fillWidth: true; Layout.fillHeight: true
                        points: window.tracePoints; column: 2; limit: window.session.gyroLimit
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Label { text: "掉帧 " + window.session.dropped; color: "#a6b9c9" }
            Label { text: "坏帧 " + window.session.rejected; color: "#a6b9c9"; Layout.leftMargin: 9 }
            Label { visible: window.session.recording; text: "●  正在录制"; color: "#f1ba8a"; Layout.leftMargin: 9 }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                elide: Text.ElideRight
                color: "#f1ba8a"
                text: window.session.error
            }
        }
    }
}
