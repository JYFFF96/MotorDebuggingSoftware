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
    # RC files resolve icon paths from the build directory on MSVC.
    configure_file(resources/app.ico ${CMAKE_CURRENT_BINARY_DIR}/app.ico COPYONLY)
    target_sources(MotorDebuggingSoftware PRIVATE resources/app.rc)

    # Deploy ControlCAN.dll next to the EXE after each successful build.
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libs/ControlCAN.dll")
        add_custom_command(TARGET MotorDebuggingSoftware POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_CURRENT_SOURCE_DIR}/libs/ControlCAN.dll"
                "$<TARGET_FILE_DIR:MotorDebuggingSoftware>/ControlCAN.dll"
            COMMENT "Copying ControlCAN.dll to output directory")
    else()
        message(WARNING "libs/ControlCAN.dll not found; CAN runtime will not work until the vendor DLL is added.")
    endif()
endif()

# Deploy runtime configuration beside the executable for both Debug and Release.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/config/config.ini")
    add_custom_command(TARGET MotorDebuggingSoftware POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_FILE_DIR:MotorDebuggingSoftware>/config"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/config/config.ini"
            "$<TARGET_FILE_DIR:MotorDebuggingSoftware>/config/config.ini"
        COMMENT "Copying config.ini to output/config")
endif()

# Keep the executable in the build directory's output folder.
# Separate Qt Creator Debug/Release build directories remain independent.
set_target_properties(MotorDebuggingSoftware PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/output"
)
foreach(config Debug Release RelWithDebInfo MinSizeRel)
    string(TOUPPER "${config}" config_upper)
    set_target_properties(MotorDebuggingSoftware PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY_${config_upper} "${CMAKE_BINARY_DIR}/output"
    )
endforeach()

target_link_libraries(MotorDebuggingSoftware PRIVATE Qt6::Widgets)
