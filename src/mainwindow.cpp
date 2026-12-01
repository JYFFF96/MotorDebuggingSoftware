#include "mainwindow.h"
#include "motorprotocol.h"
#include <QApplication>
#include <QDateTime>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QMessageBox>
#include <QDialogButtonBox>
#include <QDialog>
#include <QFormLayout>
#include <QSplitter>
#include <QScrollArea>
#include <QDoubleSpinBox>
#include <QFrame>
#include <QButtonGroup>
#include <QSizePolicy>
#include <QSettings>
#include <QRegularExpression>
#include <QMouseEvent>
#include <functional>

class ClickableFrame : public QFrame
{
public:
    using QFrame::QFrame;
    std::function<void()> clicked;
protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            event->accept();
            return;
        }
        QFrame::mousePressEvent(event);
    }
    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && rect().contains(event->pos())) {
            if (clicked) clicked();
            event->accept();
            return;
        }
        QFrame::mouseReleaseEvent(event);
    }
};

static QLabel *valueLabel(const QString &v="--")
{
    auto *l=new QLabel(v);l->setObjectName("metricValue");return l;
}
static QFrame *panel(const QString &title,QWidget *content,QWidget *parent=nullptr)
{
    auto *f=new QFrame(parent);f->setObjectName("panel");auto *v=new QVBoxLayout(f);v->setContentsMargins(14,10,14,12);v->setSpacing(10);
    auto *t=new QLabel(title);t->setObjectName("panelTitle");v->addWidget(t);v->addWidget(content);return f;
}
MainWindow::MainWindow(QWidget *parent):QMainWindow(parent)
{
    setWindowTitle("新能源汽车驱动电机调试软件");resize(1500,920);setMinimumSize(1100,720);
    auto *root=new QWidget;setCentralWidget(root);auto *outer=new QHBoxLayout(root);outer->setContentsMargins(0,0,0,0);outer->setSpacing(0);
    // Left navigation: brand, adapter status, grouped pages and footer.
    auto *side = new QWidget;
    side->setObjectName("sidebar");
    side->setFixedWidth(249);
    auto *sv = new QVBoxLayout(side);
    sv->setContentsMargins(10, 12, 10, 12);
    sv->setSpacing(8);

    auto *brandCard = new QFrame;
    brandCard->setObjectName("brandCard");
    auto *brandLayout = new QHBoxLayout(brandCard);
    brandLayout->setContentsMargins(6, 4, 6, 4);
    brandLayout->setSpacing(9);
    auto *avatar = new QLabel("M");
    avatar->setObjectName("appAvatar");
    avatar->setAlignment(Qt::AlignCenter);
    avatar->setFixedSize(34, 34);
    auto *brandText = new QWidget;
    auto *brandTextLayout = new QVBoxLayout(brandText);
    brandTextLayout->setContentsMargins(0, 0, 0, 0);
    brandTextLayout->setSpacing(2);
    auto *brandTitle = new QLabel("新能源汽车驱动电机调试软件");
    brandTitle->setObjectName("brandTitle");
    auto *brandSubTitle = new QLabel("中置电机 · 通讯协议 V5.2");
    brandSubTitle->setObjectName("brandSubTitle");
    brandTextLayout->addWidget(brandTitle);
    brandTextLayout->addWidget(brandSubTitle);
    brandLayout->addWidget(avatar);
    brandLayout->addWidget(brandText, 1);
    sv->addWidget(brandCard);

    auto *connectCard = new ClickableFrame;
    connectCard->setObjectName("connectCard");
    connectCard->setCursor(Qt::PointingHandCursor);
    connectCard->setFixedHeight(52);
    auto *connectLayout = new QHBoxLayout(connectCard);
    connectLayout->setContentsMargins(12, 8, 12, 8);
    connectLayout->setSpacing(10);

    auto *connectIcon = new QLabel("⚙");
    connectIcon->setObjectName("connectIcon");
    connectIcon->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto *connectTitle = new QLabel("设备连接");
    connectTitle->setObjectName("connectTitle");
    connectTitle->setAttribute(Qt::WA_TransparentForMouseEvents);
    sideConnectionState_ = new QLabel(adapter_.isConnected() ? "● 已连接" : "● 未连接");
    sideConnectionState_->setObjectName("sideConnectionState");
    sideConnectionState_->setAttribute(Qt::WA_TransparentForMouseEvents);

    connectLayout->addWidget(connectIcon);
    connectLayout->addWidget(connectTitle);
    connectLayout->addStretch(1);
    connectLayout->addWidget(sideConnectionState_);
    connectCard->clicked = [this]() { toggleConnection(); };
    sv->addWidget(connectCard);

    auto addGroupTitle = [sv](const QString &text) {
        auto *label = new QLabel(text);
        label->setObjectName("navGroupTitle");
        sv->addWidget(label);
    };
    auto *navGroup = new QButtonGroup(this);
    navGroup->setExclusive(true);
    auto addNavButton = [this, sv, navGroup](const QString &glyph, const QString &text, int pageIndex, bool checked = false) {
        auto *button = new QPushButton(glyph + "   " + text);
        button->setObjectName("navButton");
        button->setCheckable(true);
        button->setChecked(checked);
        button->setCursor(Qt::PointingHandCursor);
        button->setMinimumHeight(42);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        navGroup->addButton(button);
        sv->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, pageIndex]() { showPage(pageIndex); });
    };

    addGroupTitle("运行监控");
    addNavButton("◉", "实时监控", 0, true);
    addNavButton("∿", "实时波形", 1);
    addGroupTitle("调试控制");
    addNavButton("≡", "报文与指令", 2);
    addNavButton("!", "故障诊断", 3);
    addGroupTitle("协议资料");
    addNavButton("▤", "协议对照", 4);

    sv->addStretch();
    auto *footer = new QLabel("●  USBCAN-II · 等待连接\n通讯协议 V5.2 · 2022.06.30");
    footer->setObjectName("sidebarFooter");
    footer->setWordWrap(true);
    sv->addWidget(footer);
    outer->addWidget(side);
    auto *right=new QWidget;auto *rv=new QVBoxLayout(right);rv->setContentsMargins(0,0,0,0);rv->setSpacing(0);outer->addWidget(right,1);
    auto *top=new QWidget;top->setObjectName("topbar");auto *th=new QHBoxLayout(top);th->setContentsMargins(18,10,18,10);
    auto *title=new QLabel("新能源汽车驱动电机调试软件  |  中置电机通讯协议 V5.2 · 标准 CAN · Intel 小端");title->setObjectName("topTitle");th->addWidget(title);th->addStretch();
    rv->addWidget(top);
    pages_=new QStackedWidget;pages_->setContentsMargins(18,16,18,18);pages_->addWidget(buildDashboard());pages_->addWidget(buildWavePage());pages_->addWidget(buildCanPage());pages_->addWidget(buildFaultPage());pages_->addWidget(buildProtocolPage());rv->addWidget(pages_,1);
    applyStyle();connect(&adapter_,&CanAdapter::framesReceived,this,&MainWindow::onFrames);
    connect(&waveTimer_,&QTimer::timeout,this,&MainWindow::updateWave);waveTimer_.start(100);
}
MainWindow::~MainWindow(){adapter_.closeDevice();}
void MainWindow::applyStyle()
{
    setStyleSheet(R"(
    QWidget{background:#0a0f18;color:#dce7f8;font-family:"Microsoft YaHei UI";font-size:9pt}
    #sidebar{background:#080d15;border-right:1px solid #1b293b}
    #brandCard{background:transparent;border:0}
    #appAvatar{background:#56b7ff;color:#071321;font-size:16pt;font-weight:800;border-radius:8px}
    #brandTitle{background:transparent;color:#eff7ff;font-size:9pt;font-weight:700}
    #brandSubTitle{background:transparent;color:#7188a8;font-size:8pt}
    #connectCard{background:#0c1421;border:1px solid #223249;border-radius:9px}#connectCard:hover{background:#111e2e;border:1px solid #34708c}#connectCard:pressed{background:#14263a;border:1px solid #55b9dc}
    #connectIcon{background:transparent;color:#65d3f2;font-size:11pt}
    #connectTitle{background:transparent;color:#eaf3ff;font-size:9pt;font-weight:700}
    #sideConnectionState{background:transparent;color:#7e91ab;font-size:8pt}
    #navGroupTitle{background:transparent;color:#526985;font-size:8pt;font-weight:600;padding:8px 7px 1px 7px}
    #navButton{background:transparent;border:1px solid transparent;border-radius:7px;text-align:left;padding:9px 11px;color:#9db1ce;font-size:9.5pt}
    #navButton:hover{background:#0d1726;border:1px solid #203247;color:#dcecff}
    #navButton:checked{background:#102333;border:1px solid #21445b;color:#75dcfa;font-weight:700}
    #sidebarFooter{background:transparent;color:#637b99;font-size:8pt;border-top:1px solid #182638;padding-top:10px}
    #canConnectionDialog{background:#101827;border:1px solid #26364c;border-radius:10px}
    #dialogIcon{background:#56b7ff;color:#071321;font-size:8pt;font-weight:800;border-radius:4px;padding:3px 5px}
    #dialogHeading{background:transparent;color:#eaf3ff;font-size:11pt;font-weight:700}
    #dialogStatus{background:transparent;color:#8292a9;font-size:8pt}
    #connectionSummary{background:#0b1220;border:1px dashed #26364c;border-radius:6px;color:#7188a8;padding:10px;font-size:8pt}
    #topbar{background:#0b111c;border-bottom:1px solid #1b293b}
    #topTitle{font-weight:700;color:#eaf4ff}
    #panel{background:#101827;border:1px solid #1d2a3d;border-radius:10px}
    #panelTitle{font-size:11pt;font-weight:700;color:#e9f3ff;border-bottom:1px solid #1d2a3d;padding-bottom:8px}
    #metricValue{font-size:21pt;font-weight:700;color:#eff6ff}
    #muted{color:#7188a8;font-size:8pt}
    QPushButton{background:#172438;border:1px solid #2a3d56;border-radius:5px;padding:7px 12px;color:#dce7f8}
    QPushButton:hover{border-color:#55c8e7;color:#6bd7f3}
    QPushButton:disabled{color:#58677c;background:#101827}
    #primaryButton{background:#1b7895;border-color:#2d9fbd;color:white;font-weight:700}
    QLineEdit,QSpinBox,QComboBox,QPlainTextEdit{background:#0b1220;border:1px solid #26364c;border-radius:4px;padding:6px;color:#dce7f8;selection-background-color:#1b7895}
    QTableWidget{background:#0d1522;alternate-background-color:#111c2c;gridline-color:#1e2b3e;border:1px solid #1d2a3d}
    QHeaderView::section{background:#172235;color:#8fa6c4;border:0;padding:7px}
    QCheckBox{spacing:7px;color:#a9bdd8}
    QTabWidget::pane{border:1px solid #24354b}
    QScrollBar:vertical{background:#0b1220;width:10px}
    QScrollBar::handle:vertical{background:#2b3d55;border-radius:4px}
    )");
}
QWidget *MainWindow::buildDashboard()
{
    auto *page=new QWidget;auto *v=new QVBoxLayout(page);v->setSpacing(12);
    auto *status=new QHBoxLayout;
    statusSummary_=new QLabel("● MCU 系统状态：等待数据");statusSummary_->setObjectName("panelTitle");status->addWidget(statusSummary_);
    status->addStretch();auto *sim=new QPushButton("载入演示数据");status->addWidget(sim);
    connect(sim,&QPushButton::clicked,this,[this](){static double n=0;n+=0.4;MotorState s;s.hasStatus1=s.hasStatus2=s.hasStatus3=true;s.enabled=true;s.driveModeSpeed=true;s.systemState=1;s.speedRpm=1200+qSin(n)*80;s.torqueNm=14+qCos(n)*2;s.motorTempC=30+qSin(n/4)*2;s.controllerTempC=28+qCos(n/5)*2;s.busVoltageV=71.7;s.busCurrentA=27.4;s.phaseCurrentA=5.8;s.position=32767;s.errorCode=0;state_=s;updateDashboard();wave_->appendValue(s.speedRpm);});v->addLayout(status);
    auto *ggrid=new QGridLayout;const QStringList gt={"实际转速","实际转矩","电机温度","控制器温度"};const QStringList gu={"rpm","N·m","°C","°C"};const double lo[]={-30000,-1000, -40,-40},hi[]={30000,1000,205,205};
    for(int i=0;i<4;++i){auto *g=new GaugeWidget(gt[i],gu[i],lo[i],hi[i]);gauges_<<g;ggrid->addWidget(g,0,i);}auto *gwrap=new QWidget;gwrap->setLayout(ggrid);v->addWidget(gwrap,2);
    auto *bottom=new QHBoxLayout;auto *params=new QGridLayout;
    const QStringList pnames={"母线电压","母线电流","相电流","当前位置"};
    for(int i=0;i<4;++i){auto *card=new QFrame;card->setObjectName("panel");auto *cv=new QVBoxLayout(card);cv->addWidget(new QLabel(pnames[i]));paramLabels_[i]=valueLabel();cv->addWidget(paramLabels_[i]);params->addWidget(card,i/2,i%2);}
    auto *pwrap=new QWidget;pwrap->setLayout(params);bottom->addWidget(panel("电气参数",pwrap),1);
    auto *stateBox=new QVBoxLayout;faultSummary_=new QLabel("故障代码：无故障");faultSummary_->setObjectName("metricValue");stateBox->addWidget(faultSummary_);stateBox->addWidget(new QLabel("MCU 状态与限功率标志按协议报文实时更新。"));auto *stateWidget=new QWidget;stateWidget->setLayout(stateBox);bottom->addWidget(panel("状态与故障",stateWidget),1);
    auto *bottomWidget=new QWidget;bottomWidget->setLayout(bottom);v->addWidget(bottomWidget,1);
    return page;
}
QWidget *MainWindow::buildWavePage()
{
    auto *p=new QWidget;auto *v=new QVBoxLayout(p);auto *row=new QHBoxLayout;waveMetric_=new QComboBox;waveMetric_->addItems({"实际转速","实际转矩","母线电压","母线电流","相电流","当前位置","电机温度","控制器温度"});row->addWidget(new QLabel("波形参数"));row->addWidget(waveMetric_);row->addStretch();auto *clear=new QPushButton("清除波形");row->addWidget(clear);v->addLayout(row);
    wave_=new WaveformWidget;v->addWidget(panel("实时波形 · 最近 60 秒",wave_),1);
    connect(waveMetric_,&QComboBox::currentTextChanged,this,[this](const QString &s){QString u="";if(s=="实际转速")u="rpm";else if(s=="实际转矩")u="N·m";else if(s=="母线电压")u="V";else if(s=="母线电流"||s=="相电流")u="A";else if(s=="当前位置")u="cnt";else u="°C";wave_->setSeriesName(s,u);});
    connect(clear,&QPushButton::clicked,wave_,&WaveformWidget::clear);return p;
}
QWidget *MainWindow::buildCanPage()
{
    auto *p=new QWidget;auto *v=new QVBoxLayout(p);
    frameTable_=new QTableWidget(0,6);frameTable_->setHorizontalHeaderLabels({"时间戳","方向","帧类型","CAN ID","DATA[0..7]","解析（协议字段）"});frameTable_->horizontalHeader()->setSectionResizeMode(5,QHeaderView::Stretch);frameTable_->horizontalHeader()->setSectionResizeMode(0,QHeaderView::ResizeToContents);frameTable_->setAlternatingRowColors(true);frameTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);v->addWidget(panel("CAN 报文监视",frameTable_),3);
    auto *form=new QGridLayout;rawId_=new QLineEdit("201");rawData_=new QLineEdit("00 00 00 00 00 00 00 00");form->addWidget(new QLabel("帧 ID (HEX)"),0,0);form->addWidget(rawId_,0,1);form->addWidget(new QLabel("数据（最多 8 字节）"),0,2);form->addWidget(rawData_,0,3);auto *sendRaw=new QPushButton("发送原始报文");form->addWidget(sendRaw,0,4);connect(sendRaw,&QPushButton::clicked,this,&MainWindow::sendRawFrame);
    torque_=new QSpinBox;torque_->setRange(-1000,1000);torque_->setSuffix(" N·m");speed_=new QSpinBox;speed_->setRange(-30000,30000);speed_->setSuffix(" rpm");position_=new QSpinBox;position_->setRange(-32768,32767);driveMode_=new QComboBox;driveMode_->addItems({"扭矩控制","速度控制","位置控制"});enableCommand_=new QCheckBox("使能位（风险操作）");locateCommand_=new QCheckBox("定位指令");form->addWidget(new QLabel("驱动模式"),1,0);form->addWidget(driveMode_,1,1);form->addWidget(new QLabel("转矩指令"),1,2);form->addWidget(torque_,1,3);form->addWidget(new QLabel("转速指令"),2,0);form->addWidget(speed_,2,1);form->addWidget(new QLabel("位置指令"),2,2);form->addWidget(position_,2,3);form->addWidget(enableCommand_,3,0,1,2);form->addWidget(locateCommand_,3,2);auto *send=new QPushButton("发送一次 VCU1_Command");send->setObjectName("primaryButton");form->addWidget(send,3,3,1,2);connect(send,&QPushButton::clicked,this,&MainWindow::sendCommand);
    commandPreview_=new QLabel;commandPreview_->setObjectName("muted");form->addWidget(commandPreview_,4,0,1,5);
    auto refreshPreview=[this](){MotorCommand c;c.enable=enableCommand_->isChecked();c.driveMode=quint8(driveMode_->currentIndex());c.locate=locateCommand_->isChecked();c.torqueNm=torque_->value();c.speedRpm=qint16(speed_->value());c.position=qint16(position_->value());const CanFrame f=MotorProtocol::buildCommand(c,nodeId_);QString bytes;for(int i=0;i<8;++i){if(i)bytes+=' ';bytes+=QString("%1").arg(quint8(f.data[i]),2,16,QChar('0')).toUpper();}commandPreview_->setText("待发送 DATA（Intel 小端）："+bytes);};
    connect(torque_,qOverload<int>(&QSpinBox::valueChanged),this,[refreshPreview](int){refreshPreview();});
    connect(speed_,qOverload<int>(&QSpinBox::valueChanged),this,[refreshPreview](int){refreshPreview();});
    connect(position_,qOverload<int>(&QSpinBox::valueChanged),this,[refreshPreview](int){refreshPreview();});
    connect(driveMode_,&QComboBox::currentIndexChanged,this,[refreshPreview](int){refreshPreview();});
    connect(enableCommand_,&QCheckBox::toggled,this,[refreshPreview](bool){refreshPreview();});
    connect(locateCommand_,&QCheckBox::toggled,this,[refreshPreview](bool){refreshPreview();});
    refreshPreview();
    auto *w=new QWidget;w->setLayout(form);v->addWidget(panel("报文发送 · 参数化指令",w),1);
    logView_=new QPlainTextEdit;logView_->setReadOnly(true);logView_->setMaximumBlockCount(200);v->addWidget(panel("操作日志",logView_),1);return p;
}
QWidget *MainWindow::buildFaultPage()
{
    auto *p=new QWidget;auto *v=new QVBoxLayout(p);faultTable_=new QTableWidget(0,3);faultTable_->setHorizontalHeaderLabels({"故障代码","故障名称","当前状态"});faultTable_->horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch);
    const int codes[]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,20,21,22,23,27,29,35,37,40,41};
    for(int c:codes){int r=faultTable_->rowCount();faultTable_->insertRow(r);faultTable_->setItem(r,0,new QTableWidgetItem(QString("0x%1").arg(c,2,16,QChar('0')).toUpper()));faultTable_->setItem(r,1,new QTableWidgetItem(MotorProtocol::faultName(c)));faultTable_->setItem(r,2,new QTableWidgetItem(c==0?"正常":"未触发"));}v->addWidget(panel("故障代码表 · Status1 Byte7",faultTable_),3);
    limitTable_=new QTableWidget(13,3);
    limitTable_->setHorizontalHeaderLabels({"协议位","限功率/故障标志","状态"});
    limitTable_->horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch);
    const QString limitNames[]={"电机过温限功率","控制器过温限功率","过压限功率","欠压限功率","相电流限功率","母线电流限功率","超速限速","过载限幅","功率超限限功率","控制器温度传感器损坏限功率","电机温度传感器损坏限功率","母线电流传感器故障","通讯故障"};
    for(int i=0;i<13;++i){limitTable_->setItem(i,0,new QTableWidgetItem(QString("Bit%1").arg(48+i)));limitTable_->setItem(i,1,new QTableWidgetItem(limitNames[i]));limitTable_->setItem(i,2,new QTableWidgetItem("未触发"));}
    v->addWidget(panel("限功率模式位 · Status2 Byte6-7",limitTable_),2);
    auto *hint=new QLabel("故障码定义来自通讯协议第 4 章。0 表示无故障；非零代码显示对应故障名称。是否需要停车/降功率，应结合控制器厂家安全规范判断。");hint->setWordWrap(true);v->addWidget(panel("诊断说明",hint));return p;
}
QWidget *MainWindow::buildProtocolPage()
{
    auto *p=new QWidget;auto *v=new QVBoxLayout(p);auto *table=new QTableWidget(0,5);table->setHorizontalHeaderLabels({"报文名称","CAN ID（NodeId=1）","方向","周期","定义"});table->horizontalHeader()->setSectionResizeMode(4,QHeaderView::Stretch);
    const QString rows[][5]={{"VCU1_Command","0x201","VCU → MCU","20 ms","使能、驱动模式、定位、TorqueCmd、SpeedCmd、PosCmd"},{"MCU_Status1","0x181","MCU → VCU","20 ms","使能状态、模式、电磁刹、系统状态、实际转矩/转速、温度、故障码"},{"MCU_Status2","0x281","MCU → VCU","100 ms","母线电压、母线电流、相电流、限功率位"},{"MCU_Status3","0x381","MCU → VCU","10 ms","当前位置 PosFdk"}};
    for(auto &line:rows){int r=table->rowCount();table->insertRow(r);for(int c=0;c<5;++c)table->setItem(r,c,new QTableWidgetItem(line[c]));}
    v->addWidget(panel("CAN ID 分配",table));
    auto *details=new QTableWidget(0,4);details->setHorizontalHeaderLabels({"字段","字节","比例/偏移","范围/说明"});details->horizontalHeader()->setSectionResizeMode(3,QHeaderView::Stretch);
    const QString d[][4]={{"TorqueCmd / TorqueFdk","Byte1-2","0.1 Nm/bit，偏移 -1000 Nm","-1000～1000 Nm；正值前进，负值后退"},{"SpeedCmd / SpeedFdk","Byte3-4","1 rpm/bit，偏移 -30000","-30000～30000 rpm"},{"PosCmd / PosFdk","Byte5-6 / Byte0-1","1 count/bit，偏移 -32768","正前方 0；左转 90°=-250；右转 90°=250"},{"MotorTemp / ControlTemp","Byte5 / Byte6","1 °C/bit，偏移 -40","-40～205 °C"},{"Udc","Status2 Byte0-1","0.1 V/bit","0～200 V"},{"Idc","Status2 Byte2-3","0.1 A/bit，偏移 -1000 A","-1000～1000 A"},{"Iphase","Status2 Byte4-5","0.1 A/bit","0～1000 A"}};
    for(auto &line:d){int r=details->rowCount();details->insertRow(r);for(int c=0;c<4;++c)details->setItem(r,c,new QTableWidgetItem(line[c]));}
    v->addWidget(panel("字段速查 · Intel 小端",details),2);
    auto *note=new QLabel("协议文件名为 V5.2_20220630，正文首页标注 V5.1 / 2022.05.31。第 3.4 节标题写作“驱动电机状态 2”，但报文名称和 ID 为 MCU_Status3 / 0x380+NodeId；软件按报文名称与 ID 解析，不擅自改写原文。CAN 波特率 250/500 kbit/s，由用户确认。");note->setWordWrap(true);v->addWidget(panel("协议备注",note));return p;
}
void MainWindow::toggleConnection()
{
    auto updateSidebar = [this](bool connected) {
        if (sideConnectionState_) {
            sideConnectionState_->setText(connected ? "● 已连接" : "● 未连接");
            sideConnectionState_->setStyleSheet(connected ? "color:#55d6a2;" : "color:#8292a9;");
        }
        if (auto *footer = findChild<QLabel*>("sidebarFooter"))
            footer->setText(connected ? "●  USBCAN-II · 已连接\n通讯协议 V5.2 · 2022.06.30"
                                      : "●  USBCAN-II · 等待连接\n通讯协议 V5.2 · 2022.06.30");
    };

    QDialog dialog(this);
    dialog.setWindowTitle("CAN 设备连接");
    dialog.setModal(true);
    dialog.setMinimumWidth(500);
    dialog.setObjectName("canConnectionDialog");

    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(14);

    auto *header = new QHBoxLayout;
    auto *icon = new QLabel("CAN");
    icon->setObjectName("dialogIcon");
    auto *heading = new QLabel("CAN 设备连接");
    heading->setObjectName("dialogHeading");
    auto *status = new QLabel(adapter_.isConnected() ? "● 已连接" : "● 未连接");
    status->setObjectName("dialogStatus");
    if (adapter_.isConnected())
        status->setStyleSheet("color:#55d6a2;");
    header->addWidget(icon);
    header->addWidget(heading);
    header->addStretch();
    header->addWidget(status);
    layout->addLayout(header);

    auto *form = new QFormLayout;
    form->setHorizontalSpacing(14);
    form->setVerticalSpacing(12);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    auto *deviceType = new QComboBox;
    deviceType->addItem("USBCAN-II（ControlCAN）");
    deviceType->setEnabled(false);

    auto *deviceIndex = new QComboBox;
    deviceIndex->addItems({"0", "1", "2"});
    deviceIndex->setCurrentIndex(currentDeviceIndex_);
    auto *channel = new QComboBox;
    channel->addItems({"CAN 1", "CAN 2"});
    channel->setCurrentIndex(currentChannel_);
    auto *baud = new QComboBox;
    baud->addItems({"250 kbit/s", "500 kbit/s"});
    baud->setCurrentIndex(currentBaudKbps_ == 500 ? 1 : 0);
    form->addRow("CAN 设备类型", deviceType);
    form->addRow("设备索引", deviceIndex);
    form->addRow("CAN 通道", channel);
    form->addRow("波特率", baud);
    layout->addLayout(form);

    auto *summary = new QLabel;
    summary->setObjectName("connectionSummary");
    summary->setWordWrap(true);
    auto refreshSummary = [=]() {
        summary->setText(QString("USBCAN-II · 设备 %1 · %2 · %3 · 标准帧 / 扩展帧")
                         .arg(deviceIndex->currentText(), channel->currentText(), baud->currentText()));
    };
    connect(deviceIndex, qOverload<int>(&QComboBox::currentIndexChanged), &dialog, [=](int){ refreshSummary(); });
    connect(channel, qOverload<int>(&QComboBox::currentIndexChanged), &dialog, [=](int){ refreshSummary(); });
    connect(baud, qOverload<int>(&QComboBox::currentIndexChanged), &dialog, [=](int){ refreshSummary(); });
    refreshSummary();
    layout->addWidget(summary);

    const bool initiallyConnected = adapter_.isConnected();
    deviceIndex->setEnabled(!initiallyConnected);
    channel->setEnabled(!initiallyConnected);
    baud->setEnabled(!initiallyConnected);

    auto *buttons = new QDialogButtonBox;
    auto *closeButton = buttons->addButton("关闭", QDialogButtonBox::RejectRole);
    auto *actionButton = buttons->addButton(initiallyConnected ? "断开连接" : "连接设备", QDialogButtonBox::AcceptRole);
    connect(closeButton, &QPushButton::clicked, &dialog, &QDialog::reject);
    connect(actionButton, &QPushButton::clicked, &dialog, [&, this]() {
        if (adapter_.isConnected()) {
            adapter_.closeDevice();
            updateSidebar(false);
            status->setText("● 未连接");
            status->setStyleSheet("color:#8292a9;");
            deviceIndex->setEnabled(true);
            channel->setEnabled(true);
            baud->setEnabled(true);
            actionButton->setText("连接设备");
            appendLog("CAN 已断开");
            return;
        }

        QString error;
        const int selectedBaud = baud->currentIndex() == 0 ? 250 : 500;
        const int selectedDevice = deviceIndex->currentIndex();
        const int selectedChannel = channel->currentIndex();
        if (!adapter_.openDevice(selectedDevice, selectedChannel, selectedBaud, &error)) {
            QMessageBox::warning(&dialog, "CAN 连接失败", error);
            appendLog("CAN 连接失败：" + error);
            return;
        }

        currentDeviceIndex_ = selectedDevice;
        currentChannel_ = selectedChannel;
        currentBaudKbps_ = selectedBaud;
        updateSidebar(true);
        status->setText("● 已连接");
        status->setStyleSheet("color:#55d6a2;");
        deviceIndex->setEnabled(false);
        channel->setEnabled(false);
        baud->setEnabled(false);
        actionButton->setText("断开连接");
        appendLog(QString("USBCAN-II 已连接：设备%1 / CAN%2 / %3 kbit/s")
                  .arg(selectedDevice).arg(selectedChannel + 1).arg(selectedBaud));
    });
    layout->addWidget(buttons);
    dialog.exec();
}
void MainWindow::onFrames(const QVector<CanFrame>&frames)
{
    for(const auto &f:frames){recentFrames_.append(f);if(recentFrames_.size()>500)recentFrames_.remove(0,recentFrames_.size()-500);addFrameRow(f);MotorProtocol::parse(f,nodeId_,state_);}
    updateDashboard();
}
void MainWindow::addFrameRow(const CanFrame &f,bool transmit)
{
    if(!frameTable_)return;int r=frameTable_->rowCount();frameTable_->insertRow(r);const QString stamp=QDateTime::currentDateTime().toString("HH:mm:ss.zzz");
    QString bytes;for(int i=0;i<f.data.size();++i){if(i)bytes+=' ';bytes+=QString("%1").arg(quint8(f.data[i]),2,16,QChar('0')).toUpper();}
    const QStringList cols={stamp,transmit?"TX":"RX",f.extended?"扩展帧":"标准帧",QString("0x%1").arg(f.id,3,16,QChar('0')).toUpper(),bytes,MotorProtocol::describe(f,nodeId_)};
    for(int c=0;c<cols.size();++c)frameTable_->setItem(r,c,new QTableWidgetItem(cols[c]));frameTable_->scrollToBottom();while(frameTable_->rowCount()>1000)frameTable_->removeRow(0);
}
void MainWindow::updateDashboard()
{
    if(!gauges_.isEmpty()){gauges_[0]->setValue(state_.speedRpm);gauges_[1]->setValue(state_.torqueNm);gauges_[2]->setValue(state_.motorTempC);gauges_[3]->setValue(state_.controllerTempC);}
    if(paramLabels_[0])paramLabels_[0]->setText(QString::number(state_.busVoltageV,'f',1)+" V");
    if(paramLabels_[1])paramLabels_[1]->setText(QString::number(state_.busCurrentA,'f',1)+" A");
    if(paramLabels_[2])paramLabels_[2]->setText(QString::number(state_.phaseCurrentA,'f',1)+" A");
    if(paramLabels_[3])paramLabels_[3]->setText(QString::number(state_.position)+" cnt");
    if(statusSummary_)statusSummary_->setText(QString("● MCU：%1 · 使能：%2 · 模式：%3")
       .arg(state_.systemState==0?"自检":state_.systemState==1?"待机":state_.systemState==2?"故障":"保留")
       .arg(state_.enabled?"已使能":"未使能").arg(state_.driveModeSpeed?"速度":"扭矩"));
    if(faultSummary_)faultSummary_->setText(QString("故障：%1（%2）").arg(state_.errorCode).arg(MotorProtocol::faultName(state_.errorCode)));
    if(faultTable_){for(int r=0;r<faultTable_->rowCount();++r){bool ok=false;int code=faultTable_->item(r,0)->text().mid(2).toInt(&ok,16);faultTable_->item(r,2)->setText(ok&&code==state_.errorCode&&code!=0?"当前故障":code==0&&state_.errorCode==0?"正常":"未触发");}}
    if(limitTable_){for(int i=0;i<13;++i)limitTable_->item(i,2)->setText((state_.limitFlags&(1u<<i))?"触发":"未触发");}
}
void MainWindow::sendCommand()
{
    if(!adapter_.isConnected()){QMessageBox::warning(this,"发送失败","请先连接 CAN 设备。");return;}
    MotorCommand c;c.enable=enableCommand_->isChecked();c.driveMode=quint8(driveMode_->currentIndex());c.locate=locateCommand_->isChecked();c.torqueNm=torque_->value();c.speedRpm=qint16(speed_->value());c.position=qint16(position_->value());
    const CanFrame f=MotorProtocol::buildCommand(c,nodeId_);QString data;for(int i=0;i<8;++i){if(i)data+=' ';data+=QString("%1").arg(quint8(f.data[i]),2,16,QChar('0')).toUpper();}
    const QString prompt=QString("即将发送电机控制指令：\nID: 0x%1\nDATA: %2\n使能：%3\n模式：%4\n转矩：%5 Nm\n转速：%6 rpm\n位置：%7\n\n请确认电机已固定、急停可用且周边安全。是否继续？")
        .arg(f.id,3,16,QChar('0')).arg(data).arg(c.enable?"是":"否").arg(driveMode_->currentText()).arg(c.torqueNm).arg(c.speedRpm).arg(c.position);
    if(QMessageBox::warning(this,"高风险操作确认",prompt,QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    QString err;if(!adapter_.sendFrame(f,&err)){QMessageBox::warning(this,"发送失败",err);return;}addFrameRow(f,true);appendLog("已发送 VCU1_Command: "+data);
}
void MainWindow::sendRawFrame()
{
    if(!adapter_.isConnected()){QMessageBox::warning(this,"发送失败","请先连接 CAN 设备。");return;}
    bool ok=false;quint32 id=rawId_->text().toUInt(&ok,16);if(!ok||id>0x7ff){QMessageBox::warning(this,"格式错误","标准 CAN ID 应为 0x000～0x7FF。");return;}
    const QStringList parts=rawData_->text().split(QRegularExpression("[\\s,;]+"),Qt::SkipEmptyParts);if(parts.size()>8){QMessageBox::warning(this,"格式错误","最多允许 8 个字节。");return;}
    CanFrame f;f.id=id;for(const auto &part:parts){bool b=false;int n=part.toInt(&b,16);if(!b||n<0||n>255){QMessageBox::warning(this,"格式错误","DATA 必须是十六进制字节。");return;}f.data.append(char(n));}
    if(QMessageBox::warning(this,"原始 CAN 发送确认",QString("将向 ID 0x%1 发送 %2 字节数据。该操作可能影响电机控制器，确认继续？").arg(id,3,16,QChar('0')).arg(f.data.size()),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    QString err;if(!adapter_.sendFrame(f,&err)){QMessageBox::warning(this,"发送失败",err);return;}addFrameRow(f,true);appendLog("原始帧发送成功");
}
void MainWindow::appendLog(const QString &s){if(logView_)logView_->appendPlainText(QDateTime::currentDateTime().toString("HH:mm:ss.zzz")+"  "+s);}
void MainWindow::updateWave()
{
    if(!wave_)return;const QString m=waveMetric_->currentText();double v=0;
    if(m=="实际转速")v=state_.speedRpm;else if(m=="实际转矩")v=state_.torqueNm;else if(m=="母线电压")v=state_.busVoltageV;else if(m=="母线电流")v=state_.busCurrentA;else if(m=="相电流")v=state_.phaseCurrentA;else if(m=="当前位置")v=state_.position;else if(m=="电机温度")v=state_.motorTempC;else v=state_.controllerTempC;
    if(state_.hasStatus1||state_.hasStatus2||state_.hasStatus3)wave_->appendValue(v);
}
void MainWindow::showPage(int i){pages_->setCurrentIndex(i);}
