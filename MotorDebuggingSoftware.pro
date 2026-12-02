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
    # Keep the executable and vendor runtime DLLs together in the active
    # Qt Creator build configuration's output directory.
    DESTDIR = $$OUT_PWD/output

    # Ensure the output directory exists before the linker writes the EXE.
    QMAKE_PRE_LINK += if not exist "$shell_path($DESTDIR)" mkdir "$shell_path($DESTDIR)"
    QMAKE_PRE_LINK += & if not exist "$shell_path($DESTDIR/config)" mkdir "$shell_path($DESTDIR/config)"

    # Resolve DLL paths from the project root (not the current shell directory).
    CONTROL_CAN_DLL = $$PWD/libs/ControlCAN.dll
    ECAN_VCI_DLL = $$PWD/libs/ECanVci64.dll

    exists($$CONTROL_CAN_DLL) {
        QMAKE_POST_LINK += $$QMAKE_COPY_FILE "$$shell_path($$CONTROL_CAN_DLL)" "$$shell_path($$DESTDIR/ControlCAN.dll)"
    } else {
        warning("libs/ControlCAN.dll not found; ControlCAN runtime will not work.")
    }

    exists($$ECAN_VCI_DLL) {
        # '&' separates the second copy command in the Windows post-link shell.
        QMAKE_POST_LINK += & $$QMAKE_COPY_FILE "$$shell_path($$ECAN_VCI_DLL)" "$$shell_path($$DESTDIR/ECanVci64.dll)"
    } else {
        warning("libs/ECanVci64.dll not found; ECanVci runtime will not work.")
    }

    # Deploy runtime configuration beside the executable.
    CONFIG_INI = $PWD/config/config.ini
    exists($CONFIG_INI) {
        QMAKE_POST_LINK += & $QMAKE_COPY_FILE "$shell_path($CONFIG_INI)" "$shell_path($DESTDIR/config/config.ini)"
    } else {
        warning("config/config.ini not found; default runtime settings will be used.")
    }
}
