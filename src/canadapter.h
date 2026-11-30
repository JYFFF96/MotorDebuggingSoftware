#pragma once
#include "motorprotocol.h"
#include <QLibrary>
#include <QThread>
#include <atomic>

class CanAdapter : public QThread {
    Q_OBJECT
public:
    explicit CanAdapter(QObject *parent=nullptr);
    ~CanAdapter() override;
    bool openDevice(int deviceIndex, int channel, int baudKbps, QString *error=nullptr);
    void closeDevice();
    bool sendFrame(const CanFrame &frame, QString *error=nullptr);
    bool isConnected() const { return opened_; }
signals:
    void framesReceived(const QVector<CanFrame> &frames);
    void adapterError(const QString &message);
protected:
    void run() override;
private:
#ifdef Q_OS_WIN
    struct VciCanObj {
        quint32 id;
        quint32 timestamp;
        quint8 timeFlag, sendType, remoteFlag, externFlag, dataLen;
        quint8 data[8], reserved[3];
    };
    struct VciInitConfig {
        quint32 accCode, accMask, reserved;
        quint8 filter, timing0, timing1, mode;
    };
    using OpenFn=quint32 (__stdcall *)(quint32,quint32,quint32);
    using CloseFn=quint32 (__stdcall *)(quint32,quint32);
    using InitFn=quint32 (__stdcall *)(quint32,quint32,quint32,VciInitConfig*);
    using StartFn=quint32 (__stdcall *)(quint32,quint32,quint32);
    using ReceiveFn=quint32 (__stdcall *)(quint32,quint32,quint32,VciCanObj*,quint32,int);
    using TransmitFn=quint32 (__stdcall *)(quint32,quint32,quint32,VciCanObj*,quint32);
    OpenFn openFn_=nullptr; CloseFn closeFn_=nullptr; InitFn initFn_=nullptr;
    StartFn startFn_=nullptr; ReceiveFn receiveFn_=nullptr; TransmitFn transmitFn_=nullptr;
#endif
    QLibrary library_;
    std::atomic_bool stopping_{true};
    bool opened_=false;
    quint32 deviceType_=4, deviceIndex_=0, channel_=0;
};
