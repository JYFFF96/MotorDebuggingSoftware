#pragma once
#include <QByteArray>
#include <QMetaType>
#include <QString>
#include <QVector>
#include <QtGlobal>

struct CanFrame {
    quint32 id = 0;
    QByteArray data;
    bool extended = false;
    bool remote = false;
    qint64 timestampMs = 0;
};
Q_DECLARE_METATYPE(CanFrame)
Q_DECLARE_METATYPE(QVector<CanFrame>)

struct MotorState {
    bool hasStatus1=false, hasStatus2=false, hasStatus3=false;
    bool enabled=false, driveModeSpeed=false, brakeReleased=false;
    int systemState=0, errorCode=0;
    double torqueNm=0, speedRpm=0, motorTempC=0, controllerTempC=0;
    double busVoltageV=0, busCurrentA=0, phaseCurrentA=0;
    qint16 position=0;
    quint16 limitFlags=0;
};

struct MotorCommand {
    bool enable=false;
    quint8 driveMode=0; // 0 torque, 1 speed, 2 position
    bool locate=false;
    double torqueNm=0;
    qint16 speedRpm=0;
    qint16 position=0;
};

class MotorProtocol {
public:
    static constexpr quint32 commandBaseId=0x200;
    static constexpr quint32 status1BaseId=0x180;
    static constexpr quint32 status2BaseId=0x280;
    static constexpr quint32 status3BaseId=0x380;
    static constexpr int defaultNodeId=1;
    static QString frameName(quint32 id, int nodeId=defaultNodeId);
    static bool parse(const CanFrame &frame, int nodeId, MotorState &state, QString *description=nullptr);
    static CanFrame buildCommand(const MotorCommand &command, int nodeId=defaultNodeId);
    static QString faultName(int code);
    static QString describe(const CanFrame &frame, int nodeId=defaultNodeId);
    static quint16 readU16LE(const QByteArray &data, int offset);
    static qint16 readS16LE(const QByteArray &data, int offset);
    static void writeU16LE(QByteArray &data, int offset, quint16 value);
};
