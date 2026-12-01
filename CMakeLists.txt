cmake_minimum_required(VERSION 3.21)
project(MotorDebuggingSoftware VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets)
qt_add_executable(MotorDebuggingSoftware
    src/main.cpp
    src/mainwindow.h src/mainwindow.cpp
    src/motorprotocol.h src/motorprotocol.cpp
    src/canadapter.h src/canadapter.cpp
    src/widgets.h src/widgets.cpp
    resources/app.qrc
)
if(WIN32)
    target_sources(MotorDebuggingSoftware PRIVATE resources/app.rc)
endif()
target_link_libraries(MotorDebuggingSoftware PRIVATE Qt6::Widgets)
