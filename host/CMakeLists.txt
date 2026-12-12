cmake_minimum_required(VERSION 3.23)
project(lspi-mpu6050-host VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick QuickControls2 Quick3D SerialPort)
qt_standard_project_setup(REQUIRES 6.8)

add_library(imu_core STATIC imu.cpp imu.h ../src/gyro_calibration.c)
target_link_libraries(imu_core PUBLIC Qt6::Gui)
target_include_directories(imu_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

qt_add_executable(lspi-mpu6050-host main.cpp session.cpp session.h)
set_target_properties(lspi-mpu6050-host PROPERTIES MACOSX_BUNDLE TRUE)
qt_add_qml_module(lspi-mpu6050-host URI Lspi.Imu
    QML_FILES Main.qml DroneView.qml QuadcopterModel.qml DroneGeometry.js TracePlot.qml)
target_link_libraries(lspi-mpu6050-host PRIVATE
    imu_core Qt6::Quick Qt6::QuickControls2 Qt6::Quick3D Qt6::SerialPort)

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(imu_tests ../tests/imu_tests.cpp ../src/attitude.c session.cpp session.h)
    target_link_libraries(imu_tests PRIVATE imu_core Qt6::Test Qt6::SerialPort)
    add_test(NAME imu_tests COMMAND imu_tests)
endif()
