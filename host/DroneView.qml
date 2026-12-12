pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick3D

Item {
    id: root
    required property quaternion attitude
    property bool spinning: false
    readonly property real defaultYaw: 144
    readonly property real defaultPitch: -33
    readonly property real defaultDistance: 460
    property real orbitYaw: defaultYaw
    property real orbitPitch: defaultPitch
    property real distance: defaultDistance

    View3D {
        anchors.fill: parent
        camera: orbitCamera
        environment: SceneEnvironment {
            backgroundMode: SceneEnvironment.Color
            clearColor: "#141d27"
            antialiasingMode: SceneEnvironment.MSAA
            antialiasingQuality: SceneEnvironment.Medium
        }

        Node {
            eulerRotation.y: root.orbitYaw
            Node {
                eulerRotation.x: root.orbitPitch
                PerspectiveCamera { id: orbitCamera; z: root.distance; fieldOfView: 37 }
            }
        }

        DirectionalLight {
            eulerRotation: Qt.vector3d(-51, 157, 0)
            brightness: 2.05
            color: "#fff0dc"
            ambientColor: "#616a7b"
            castsShadow: true
        }
        DirectionalLight {
            eulerRotation: Qt.vector3d(-27, -51, 0)
            brightness: 1.05
            color: "#a4caff"
        }
        DirectionalLight {
            eulerRotation: Qt.vector3d(-18, 25, 0)
            brightness: 0.65
            color: "#c9eee4"
        }

        PrincipledMaterial {
            id: stage
            baseColor: "#192631"
            roughness: 1
        }
        PrincipledMaterial {
            id: grid
            baseColor: "#3a4857"
            lighting: PrincipledMaterial.NoLighting
        }
        Model {
            source: "#Cylinder"
            y: -105
            scale: Qt.vector3d(8, 0.02, 8)
            castsShadows: false
            materials: [stage]
        }
        Node {
            y: -103.7
            Repeater3D {
                model: 13
                Node {
                    id: gridLine
                    required property int index
                    Model {
                        source: "#Cube"
                        x: (gridLine.index - 6) * 38
                        scale: Qt.vector3d(0.006, 0.004, 4.56)
                        castsShadows: false
                        materials: [grid]
                    }
                    Model {
                        source: "#Cube"
                        z: (gridLine.index - 6) * 38
                        scale: Qt.vector3d(4.56, 0.004, 0.006)
                        castsShadows: false
                        materials: [grid]
                    }
                }
            }
        }
        QuadcopterModel {
            rotation: root.attitude
            spinning: root.spinning && root.visible
            rotorRpm: rotorSpeed.value
            Behavior on rotation {
                enabled: root.spinning
                QuaternionAnimation { duration: 12 }
            }
        }
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton
        cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
        property real previousX
        property real previousY
        onPressed: mouse => { previousX = mouse.x; previousY = mouse.y }
        onPositionChanged: mouse => {
            if (!pressed)
                return
            root.orbitYaw -= (mouse.x - previousX) * 0.5
            root.orbitPitch = Math.max(-82, Math.min(3, root.orbitPitch - (mouse.y - previousY) * 0.4))
            previousX = mouse.x
            previousY = mouse.y
        }
        onWheel: wheel => {
            root.distance = Math.max(300, Math.min(900, root.distance - wheel.angleDelta.y * 0.35))
            wheel.accepted = true
        }
    }
    Rectangle {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: 12
        implicitWidth: speedControls.implicitWidth + 22
        implicitHeight: 40
        radius: 5
        color: "#172531"
        border.color: "#385064"

        RowLayout {
            id: speedControls
            anchors.fill: parent
            anchors.leftMargin: 11
            anchors.rightMargin: 11
            spacing: 8

            Label { text: "动画桨速"; color: "#d9e7f0" }
            Slider {
                id: rotorSpeed
                from: 0
                to: 480
                value: 170
                stepSize: 10
                snapMode: Slider.SnapAlways
                Layout.preferredWidth: 106
                Accessible.name: "动画桨速（转每分钟）"

                background: Rectangle {
                    implicitWidth: 106
                    implicitHeight: 4
                    x: rotorSpeed.leftPadding
                    y: rotorSpeed.topPadding + (rotorSpeed.availableHeight - height) / 2
                    width: rotorSpeed.availableWidth
                    height: implicitHeight
                    radius: 2
                    color: "#3b5161"
                    Rectangle {
                        width: parent.width * rotorSpeed.visualPosition
                        height: parent.height
                        radius: parent.radius
                        color: "#5cceb2"
                    }
                }
                handle: Rectangle {
                    implicitWidth: 14
                    implicitHeight: 14
                    x: rotorSpeed.leftPadding + rotorSpeed.visualPosition * (rotorSpeed.availableWidth - width)
                    y: rotorSpeed.topPadding + (rotorSpeed.availableHeight - height) / 2
                    width: implicitWidth
                    height: implicitHeight
                    radius: 7
                    color: rotorSpeed.pressed ? "#c6f6e8" : "#79e7cc"
                    border.width: rotorSpeed.visualFocus ? 2 : 1
                    border.color: "#121b24"
                }
            }
            Label {
                Layout.preferredWidth: 58
                horizontalAlignment: Text.AlignRight
                text: rotorSpeed.value.toFixed(0) + " RPM"
                color: "#79e7cc"
                font.weight: Font.DemiBold
            }
        }
    }

    Button {
        text: "重置视角"
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 12
        onClicked: {
            root.orbitYaw = root.defaultYaw
            root.orbitPitch = root.defaultPitch
            root.distance = root.defaultDistance
        }
    }
}
