QT += core gui widgets
TEMPLATE = app
TARGET = MotorDebuggingSoftware
CONFIG += c++17
CONFIG -= app_bundle

SOURCES += \
    src/main.cpp \
    src/mainwindow.cpp \
    src/motorprotocol.cpp \
    src/canadapter.cpp \
    src/widgets.cpp

HEADERS += \
    src/mainwindow.h \
    src/motorprotocol.h \
    src/canadapter.h \
    src/widgets.h

INCLUDEPATH += $$PWD/src

RESOURCES += $$PWD/resources/app.qrc
win32:RC_ICONS = $$PWD/resources/app.ico

win32 {
    # Place the executable in an output folder inside the active Qt Creator
    # build directory. Debug and Release use their own build directories.
    DESTDIR = $$OUT_PWD/output

    # Deploy the vendor runtime DLL beside the executable when present.
    CONTROL_CAN_DLL = $PWD/libs/ControlCAN.dll
    exists($CONTROL_CAN_DLL) {
        QMAKE_POST_LINK += $QMAKE_COPY_FILE $shell_path($CONTROL_CAN_DLL) $shell_path($DESTDIR/ControlCAN.dll)
    } else {
        warning("libs/ControlCAN.dll not found; CAN runtime will not work until the vendor DLL is added.")
    }
}
