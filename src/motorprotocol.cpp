#include "motorprotocol.h"
#include <QtMath>

quint16 MotorProtocol::readU16LE(const QByteArray &d, int o)
{
    if (o < 0 || o + 1 >= d.size()) return 0;
    return quint16(quint8(d[o])) | (quint16(quint8(d[o+1])) << 8);
}
qint16 MotorProtocol::readS16LE(const QByteArray &d, int o) { return qint16(readU16LE(d,o)); }
void MotorProtocol::writeU16LE(QByteArray &d, int o, quint16 v)
{
    if (o < 0 || o + 1 >= d.size()) return;
    d[o]=char(v & 0xff); d[o+1]=char((v >> 8) & 0xff);
}
QString MotorProtocol::frameName(quint32 id, int node)
{
    if (id==commandBaseId+quint32(node)) return "VCU1_Command";
    if (id==status1BaseId+quint32(node)) return "MCU_Status1";
    if (id==status2BaseId+quint32(node)) return "MCU_Status2";
    if (id==status3BaseId+quint32(node)) return "MCU_Status3";
    return "Unknown";
}
bool MotorProtocol::parse(const CanFrame &f, int node, MotorState &s, QString *desc)
{
    if (f.extended || f.remote || f.data.size()!=8) return false;
    const quint32 id=f.id;
    const auto b=[&](int i){return quint8(f.data[i]);};
    if (id==status1BaseId+quint32(node)) {
        const quint8 flags=b(0);
        s.enabled=flags&0x01;
        s.driveModeSpeed=flags&0x02;
        s.brakeReleased=flags&0x04;
        s.systemState=(flags>>3)&0x03;
        s.torqueNm=readU16LE(f.data,1)*0.1-1000.0;
        s.speedRpm=readU16LE(f.data,3)-30000.0;
        s.motorTempC=b(5)-40.0;
        s.controllerTempC=b(6)-40.0;
        s.errorCode=b(7);
        s.hasStatus1=true;
    } else if (id==status2BaseId+quint32(node)) {
        s.busVoltageV=readU16LE(f.data,0)*0.1;
        s.busCurrentA=readU16LE(f.data,2)*0.1-1000.0;
        s.phaseCurrentA=readU16LE(f.data,4)*0.1;
        const quint16 bits=readU16LE(f.data,6);
        s.limitFlags=bits & 0x1fff; // document defines Bit48..Bit60; low 13 bits of this 16-bit field
        s.hasStatus2=true;
    } else if (id==status3BaseId+quint32(node)) {
        s.position=qint16(readU16LE(f.data,0)-32768);
        s.hasStatus3=true;
    } else {
        return false;
    }
    if (desc) *desc=describe(f,node);
    return true;
}
CanFrame MotorProtocol::buildCommand(const MotorCommand &c, int node)
{
    CanFrame f; f.id=commandBaseId+quint32(node); f.data=QByteArray(8,char(0));
    quint8 flags=(c.enable?1:0) | ((c.driveMode&0x03)<<1) | (c.locate?0x08:0);
    f.data[0]=char(flags);
    // Protocol uses unsigned values with offset: engineering = raw*scale + offset.
    const quint16 torqueRaw=quint16(qBound(0, qRound((c.torqueNm+1000.0)*10.0), 65535));
    const quint16 speedRaw=quint16(qBound(0, int(c.speedRpm)+30000, 65535));
    const quint16 posRaw=quint16(qBound(0, int(c.position)+32768, 65535));
    writeU16LE(f.data,1,torqueRaw);
    writeU16LE(f.data,3,speedRaw);
    writeU16LE(f.data,5,posRaw);
    return f;
}
QString MotorProtocol::faultName(int c)
{
    switch(c) {
    case 0:return "无故障"; case 1:return "U相软件过流"; case 2:return "V相软件过流";
    case 3:return "W相软件过流"; case 4:return "硬件过流"; case 5:return "功率模块故障";
    case 6:return "母线过流"; case 7:return "母线过压"; case 8:return "母线欠压";
    case 9:return "电机超速"; case 10:return "电机过载"; case 11:return "控制器过载";
    case 12:return "电机过热"; case 13:return "控制器过热"; case 14:return "电机温度传感器故障";
    case 15:return "控制器温度传感器故障"; case 16:return "电机编码器故障"; case 17:return "电机堵转故障";
    case 20:return "实时故障1"; case 21:return "相电流传感器故障"; case 22:return "母线电流传感器故障";
    case 23:return "电机失控故障"; case 27:return "预充电故障"; case 29:return "通讯故障";
    case 35:return "缺相故障"; case 37:return "上电故障"; case 40:return "实时故障2";
    case 41:return "实时故障3"; default:return "未定义故障码";
    }
}
QString MotorProtocol::describe(const CanFrame &f, int node)
{
    if(f.data.size()!=8) return "DLC错误";
    if(f.id==status1BaseId+quint32(node)) {
        const quint8 v=quint8(f.data[0]);
        return QString("使能=%1 模式=%2 电磁刹=%3 系统=%4 转矩=%5 Nm 转速=%6 rpm 电机温度=%7°C 控制器温度=%8°C 故障=%9")
            .arg(v&1).arg((v>>1)&1).arg((v>>2)&1).arg((v>>3)&3)
            .arg(readU16LE(f.data,1)*0.1-1000,0,'f',1)
            .arg(readU16LE(f.data,3)-30000)
            .arg(quint8(f.data[5])-40).arg(quint8(f.data[6])-40)
            .arg(quint8(f.data[7]));
    }
    if(f.id==status2BaseId+quint32(node))
        return QString("Udc=%1 V Idc=%2 A Iphase=%3 A 限功率位=0x%4")
            .arg(readU16LE(f.data,0)*0.1,0,'f',1)
            .arg(readU16LE(f.data,2)*0.1-1000,0,'f',1)
            .arg(readU16LE(f.data,4)*0.1,0,'f',1)
            .arg(readU16LE(f.data,6),4,16,QChar('0')).toUpper();
    if(f.id==status3BaseId+quint32(node))
        return QString("PosFdk=%1").arg(readU16LE(f.data,0)-32768);
    return frameName(f.id,node);
}
