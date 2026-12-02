#include "canadapter.h"
#include <QCoreApplication>
#include <QDir>
#include <QDateTime>
#include <cstring>

CanAdapter::CanAdapter(QObject *parent):QThread(parent)
{
    qRegisterMetaType<CanFrame>("CanFrame");
    qRegisterMetaType<QVector<CanFrame>>("QVector<CanFrame>");
}
CanAdapter::~CanAdapter(){ closeDevice(); }

bool CanAdapter::openDevice(int index,int channel,int baud,QString *error)
{
    closeDevice();
#ifndef Q_OS_WIN
    if(error)*error="ControlCAN.dll 仅支持 Windows。";
    return false;
#else
    const QString dllPath=QDir(QCoreApplication::applicationDirPath()).filePath("ControlCAN.dll");
    library_.setFileName(dllPath);
    if(!library_.load()){
        if(error)*error=QString("加载 CAN 驱动失败：%1\\n请确认 ControlCAN.dll 与程序位数一致，并已放在程序目录：%2")
            .arg(library_.errorString(),dllPath);
        return false;
    }
    openFn_=reinterpret_cast<OpenFn>(library_.resolve("VCI_OpenDevice"));
    closeFn_=reinterpret_cast<CloseFn>(library_.resolve("VCI_CloseDevice"));
    initFn_=reinterpret_cast<InitFn>(library_.resolve("VCI_InitCAN"));
    startFn_=reinterpret_cast<StartFn>(library_.resolve("VCI_StartCAN"));
    receiveFn_=reinterpret_cast<ReceiveFn>(library_.resolve("VCI_Receive"));
    transmitFn_=reinterpret_cast<TransmitFn>(library_.resolve("VCI_Transmit"));
    if(!openFn_||!closeFn_||!initFn_||!startFn_||!receiveFn_||!transmitFn_){
        if(error)*error="ControlCAN.dll 缺少必要的 VCI_* 导出函数。";
        library_.unload();return false;
    }
    deviceIndex_=quint32(index);channel_=quint32(channel);
    if(openFn_(deviceType_,deviceIndex_,0)!=1){
        if(error)*error="VCI_OpenDevice 失败，请检查 USBCAN-II 驱动和设备编号。";
        library_.unload();return false;
    }
    VciInitConfig cfg{};
    cfg.accCode=0;cfg.accMask=0xffffffffu;cfg.filter=1;cfg.mode=0;
    if(baud==250){cfg.timing0=0x01;cfg.timing1=0x1c;}
    else if(baud==500){cfg.timing0=0x00;cfg.timing1=0x1c;}
    else {closeFn_(deviceType_,deviceIndex_);library_.unload();if(error)*error="当前仅配置 250/500 kbit/s。";return false;}
    if(initFn_(deviceType_,deviceIndex_,channel_,&cfg)!=1||
       startFn_(deviceType_,deviceIndex_,channel_)!=1){
        closeFn_(deviceType_,deviceIndex_);library_.unload();
        if(error)*error="CAN 初始化/启动失败，请检查通道、波特率和终端电阻。";
        return false;
    }
    opened_=true;stopping_=false;start();return true;
#endif
}

bool CanAdapter::sendFrame(const CanFrame &frame,QString *error)
{
#ifndef Q_OS_WIN
    Q_UNUSED(frame);if(error)*error="当前平台不支持 ControlCAN.dll。";return false;
#else
    if(!opened_||!transmitFn_){if(error)*error="CAN 设备尚未连接。";return false;}
    if(frame.data.size()>8||(frame.extended?frame.id>0x1fffffffu:frame.id>0x7ffu)){
        if(error)*error="CAN ID 或 DLC 超出范围。";return false;
    }
    VciCanObj obj{};obj.id=frame.id;obj.sendType=0;
    obj.remoteFlag=frame.remote?1:0;obj.externFlag=frame.extended?1:0;
    obj.dataLen=frame.remote?0:quint8(frame.data.size());
    if(!frame.remote&&!frame.data.isEmpty())std::memcpy(obj.data,frame.data.constData(),size_t(frame.data.size()));
    const quint32 n=transmitFn_(deviceType_,deviceIndex_,channel_,&obj,1);
    if(n!=1){if(error)*error=QString("VCI_Transmit 失败，返回值 %1").arg(n);return false;}
    return true;
#endif
}
void CanAdapter::closeDevice()
{
    stopping_=true;if(isRunning())wait();
#ifdef Q_OS_WIN
    if(opened_&&closeFn_)closeFn_(deviceType_,deviceIndex_);
#endif
    opened_=false;
    if(library_.isLoaded())library_.unload();
}
void CanAdapter::run()
{
#ifdef Q_OS_WIN
    while(!stopping_){
        VciCanObj buffer[256]{};
        const quint32 n=receiveFn_(deviceType_,deviceIndex_,channel_,buffer,256,0);
        if(n>0&&n<=256){
            QVector<CanFrame> frames;frames.reserve(int(n));
            for(quint32 i=0;i<n;++i){
                if(buffer[i].dataLen>8)continue;
                CanFrame f;f.id=buffer[i].id;f.extended=buffer[i].externFlag==1;
                f.remote=buffer[i].remoteFlag==1;
                if(!f.remote)f.data=QByteArray(reinterpret_cast<const char*>(buffer[i].data),int(buffer[i].dataLen));
                f.timestampMs=QDateTime::currentMSecsSinceEpoch();frames.push_back(f);
            }
            if(!frames.isEmpty())emit framesReceived(frames);
        }
        msleep(5);
    }
#endif
}
