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

    # ControlCAN.dll is supplied by the adapter vendor; place it beside the EXE.
    # It is dynamically loaded through QLibrary; no import library is required.
}
