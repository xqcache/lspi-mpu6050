pragma ComponentBehavior: Bound

import QtQuick
import QtQuick3D
import QtQuick3D.Helpers
import "DroneGeometry.js" as DroneGeometry

Node {
    id: airframe
    property bool spinning: false
    required property real rotorRpm
    property real rotorPhase: 0

    FrameAnimation {
        id: rotorClock
        running: airframe.spinning && airframe.rotorRpm > 0
        onTriggered: {
            // RPM × 6 = degrees per second. Changes in RPM leave phase continuous.
            airframe.rotorPhase = (airframe.rotorPhase + airframe.rotorRpm * 6 * rotorClock.frameTime) % 360
        }
    }

    component ProfileMesh: ProceduralMesh {
        required property var meshData
        positions: meshData.positions
        normals: meshData.normals
        indexes: meshData.indexes
    }

    ProfileMesh {
        id: lowerDeck
        meshData: DroneGeometry.shell([[-55, 12, -8, 1.2], [-48, 22, -8, 2],
                                       [-32, 33, -8, 2.7], [-18, 34, -8, 2.7],
                                       [27, 33, -8, 2.7], [45, 25, -8, 2.2],
                                       [54, 12, -8, 1.2]], 5.2)
    }
    ProfileMesh {
        id: canopy
        meshData: DroneGeometry.shell([[-55, 10, 4, 3], [-48, 16, 5.5, 8.5],
                                       [-30, 24, 8, 14], [-10, 28, 9, 14],
                                       [10, 27, 8, 12], [31, 23.5, 4.5, 9.5],
                                       [47, 19, 2, 6], [54, 12, 0, 3]], 2.8)
    }
    ProfileMesh {
        id: crown
        meshData: DroneGeometry.shell([[-40, 8, 16.5, 1.6], [-28, 13, 21.3, 2.5],
                                       [-12, 16, 23.4, 2.15], [7, 17, 20.85, 2],
                                       [27, 14, 15.5, 1.6], [40, 9, 10.3, 1.5],
                                       [45, 4.5, 8.1, 0.8]], 3.1)
    }
    ProfileMesh {
        id: canopyInlay
        meshData: DroneGeometry.shell([[-34, 1.2, 19.0, 1.55], [-26, 2.4, 23.4, 1.3],
                                       [-13, 2.7, 25.05, 0.65], [3, 2.2, 23.5, 0.75],
                                       [13, 1.0, 21.2, 0.6]])
    }
    ProfileMesh {
        id: armMesh
        meshData: DroneGeometry.shell([[-119, 6, -4, 1.9], [-115, 11, -4, 3],
                                       [-109, 14, -4, 3.9], [-102, 14, -4, 4],
                                       [-93, 11, -5, 3.5], [-77, 8.6, -5.6, 3.2],
                                       [-52, 8, -6, 3.2], [-34, 11, -6, 3.7],
                                       [-22, 15, -6, 3.5]], 4.5)
    }
    ProfileMesh {
        id: armCover
        meshData: DroneGeometry.shell([[-91, 2, -1.5, 0.7], [-82, 4, -1.25, 1.25],
                                       [-64, 4.5, -2, 1.5], [-51, 4.5, -2, 1.3],
                                       [-43, 1.8, -1.9, 0.65]], 3.4)
    }
    ProfileMesh {
        id: runnerMesh
        meshData: DroneGeometry.shell([[-39, 1.5, -17, 1.7], [-35, 3, -20, 3.2],
                                       [-26, 4, -23, 3.8], [24, 4, -23, 3.8],
                                       [33, 3.1, -21, 3.2], [39, 1.5, -17, 1.7]], 3.3)
    }
    ProfileMesh {
        id: motorBase
        meshData: DroneGeometry.revolved([[-2, 11.4], [-1, 13], [0.8, 13.15], [2.3, 12.5], [3.1, 10.5]])
    }
    ProfileMesh {
        id: motorBell
        meshData: DroneGeometry.revolved([[7.3, 12.3], [8.5, 13.2], [12.2, 13.2],
                                          [13, 12.85], [14.3, 12.3], [15.1, 10.7]], 64, 16, 0.8)
    }
    ProfileMesh {
        id: motorAccent
        meshData: DroneGeometry.revolved([[14.9, 10.15], [15.4, 11], [16, 10.75]], 40)
    }
    ProfileMesh {
        id: motorFastener
        meshData: DroneGeometry.revolved([[0, 4.4], [1, 4.9], [3.2, 4.9], [4.1, 3.8]], 6)
    }
    ProfileMesh {
        id: cameraMount
        meshData: DroneGeometry.shell([[-14, 10.5, 0, 8], [-11, 12.5, 0, 10],
                                       [-2, 13.3, 0.5, 10.6], [4, 12.4, 1, 9.2]], 3)
    }
    ProfileMesh {
        id: lensRing
        meshData: DroneGeometry.revolved([[-16, 7.1], [-15.4, 8.7], [-14.5, 9.1],
                                          [-12.3, 9.1], [-12.0, 9.4]], 48)
    }
    ProfileMesh { id: clockwiseBlade; meshData: DroneGeometry.blade(1) }
    ProfileMesh { id: counterclockwiseBlade; meshData: DroneGeometry.blade(-1) }

    PrincipledMaterial {
        id: composite
        baseColor: "#37414a"
        roughness: 0.53
        metalness: 0.18
    }
    PrincipledMaterial {
        id: canopyFinish
        baseColor: "#253039"
        roughness: 0.32
        metalness: 0.24
        clearcoatAmount: 0.45
        clearcoatRoughnessAmount: 0.34
    }
    PrincipledMaterial {
        id: ceramic
        baseColor: "#c8c9be"
        roughness: 0.31
        metalness: 0.23
        clearcoatAmount: 0.72
        clearcoatRoughnessAmount: 0.23
    }
    PrincipledMaterial {
        id: aluminum
        baseColor: "#7c8d97"
        roughness: 0.33
        metalness: 0.58
    }
    PrincipledMaterial { id: rubber; baseColor: "#202a32"; roughness: 0.91 }
    PrincipledMaterial {
        id: propFinish
        baseColor: "#8b9da7"
        roughness: 0.27
        metalness: 0.13
        clearcoatAmount: 0.62
        clearcoatRoughnessAmount: 0.22
    }
    PrincipledMaterial { id: motorFinish; baseColor: "#546572"; roughness: 0.27; metalness: 0.63 }
    PrincipledMaterial { id: darkInsert; baseColor: "#101b24"; roughness: 0.58 }
    PrincipledMaterial { id: copper; baseColor: "#a16642"; roughness: 0.38; metalness: 0.48 }
    PrincipledMaterial {
        id: frontLight
        baseColor: "#65e6bf"
        emissiveFactor: Qt.vector3d(0.13, 0.37, 0.29)
        roughness: 0.28
    }
    PrincipledMaterial {
        id: rearLight
        baseColor: "#f18d54"
        emissiveFactor: Qt.vector3d(0.34, 0.08, 0.025)
        roughness: 0.32
    }
    PrincipledMaterial {
        id: lensGlass
        baseColor: "#263f51"
        roughness: 0.12
        metalness: 0.28
        clearcoatAmount: 1
        clearcoatRoughnessAmount: 0.09
    }

    Model { geometry: lowerDeck; materials: [composite] }
    Model { geometry: canopy; materials: [canopyFinish] }
    Model { geometry: crown; materials: [ceramic] }

    Model { geometry: canopyInlay; materials: [frontLight] }

    Node {
        y: 8.5
        z: -47
        eulerRotation.x: -7
        Model { geometry: cameraMount; materials: [darkInsert] }
        Model { geometry: lensRing; materials: [aluminum] }
        Model {
            source: "#Sphere"
            z: -16.4
            scale: Qt.vector3d(0.125, 0.125, 0.045)
            materials: [lensGlass]
        }
        Repeater3D {
            model: 2
            Model {
                required property int index
                source: "#Sphere"
                x: index === 0 ? -16.5 : 16.5
                y: -1.5
                z: -3.8
                eulerRotation.y: index === 0 ? -17 : 17
                scale: Qt.vector3d(0.09, 0.031, 0.026)
                materials: [frontLight]
            }
        }
    }

    Repeater3D {
        model: 6
        Model {
            required property int index
            source: "#Cube"
            x: index % 2 ? 23.7 : -23.7
            y: 12 - Math.floor(index / 2) * 1.9
            z: 12 + Math.floor(index / 2) * 5
            eulerRotation.x: -12
            eulerRotation.z: index % 2 ? -15 : 15
            scale: Qt.vector3d(0.038, 0.015, 0.065)
            materials: [darkInsert]
        }
    }

    Repeater3D {
        model: 4
        Model {
            required property int index
            geometry: motorFastener
            x: index % 2 === 0 ? -22 : 22
            z: index < 2 ? -38 : 39
            y: index < 2 ? 8.05 : 4.25
            scale: Qt.vector3d(0.43, 0.43, 0.43)
            eulerRotation.x: -90
            materials: [aluminum]
        }
    }

    Model {
        source: "#Cube"
        y: 1
        z: 47
        scale: Qt.vector3d(0.26, 0.038, 0.031)
        materials: [rearLight]
    }

    Repeater3D {
        model: 2
        Node {
            required property int index
            x: index === 0 ? -19 : 19
            Model { geometry: runnerMesh; materials: [rubber] }
            Model {
                source: "#Cube"
                y: -16
                scale: Qt.vector3d(0.06, 0.11, 0.49)
                materials: [composite]
            }
        }
    }

    Repeater3D {
        model: 4
        Node {
            id: arm
            required property int index
            readonly property bool forwardMotor: index === 0 || index === 3
            readonly property bool clockwise: index % 2 === 0
            eulerRotation.y: [50, 131, 229, 310][index]

            Model { geometry: armMesh; materials: [composite] }
            Model { geometry: armCover; materials: [darkInsert] }

            Node {
                z: -105
                Model {
                    geometry: motorBase
                    eulerRotation.x: -90
                    materials: [aluminum]
                }
                Model {
                    source: "#Cylinder"
                    y: 5.0
                    scale: Qt.vector3d(0.221, 0.052, 0.221)
                    materials: [copper]
                }
                Repeater3D {
                    model: 3
                    Model {
                        required property int index
                        source: "#Cube"
                        y: -0.15
                        z: 14.5 + index * 5
                        scale: Qt.vector3d(0.105, 0.016, 0.028)
                        eulerRotation.y: -18
                        materials: [arm.forwardMotor ? frontLight : aluminum]
                    }
                }

                Node {
                    y: 17.3
                    eulerRotation.y: arm.index * 31 + 8 + (arm.clockwise ? 1 : -1) * airframe.rotorPhase
                    Model {
                        geometry: motorBell
                        y: -17.3
                        eulerRotation.x: -90
                        materials: [motorFinish]
                    }
                    Model {
                        geometry: motorAccent
                        y: -17.3
                        eulerRotation.x: -90
                        materials: [arm.forwardMotor ? frontLight : aluminum]
                    }
                    Repeater3D {
                        model: 3
                        Model {
                            required property int index
                            geometry: arm.clockwise ? clockwiseBlade : counterclockwiseBlade
                            eulerRotation.y: index * 120
                            castsShadows: false
                            materials: [propFinish]
                        }
                    }
                    Model {
                        source: "#Cylinder"
                        scale: Qt.vector3d(0.17, 0.045, 0.17)
                        materials: [propFinish]
                    }
                    Model {
                        geometry: motorFastener
                        y: 1
                        eulerRotation.x: -90
                        materials: [aluminum]
                    }
                }
            }
        }
    }
}
