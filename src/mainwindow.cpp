#include "mainwindow.h"
#include "motorprotocol.h"
#include <QApplication>
#include <QDateTime>
#include <QtMath>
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
#include <QPainter>
#include <functional>

class ToggleSwitch : public QCheckBox
{
public:
    using QCheckBox::QCheckBox;
    QSize sizeHint() const override
    {
        return QSize(52 + fontMetrics().horizontalAdvance(text()), qMax(24, fontMetrics().height()));
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRect track(0, (height() - 22) / 2, 42, 22);
        const QColor trackColor = !isEnabled() ? QColor("#283444")
                                : isChecked() ? QColor("#1686a5") : QColor("#35445a");
        painter.setPen(Qt::NoPen);
        painter.setBrush(trackColor);
        painter.drawRoundedRect(track, 11, 11);
        const int knobX = isChecked() ? track.right() - 19 : track.left() + 3;
        painter.setBrush(isEnabled() ? QColor("#f4f8fc") : QColor("#a0acba"));
        painter.drawEllipse(QRect(knobX, track.top() + 3, 16, 16));
        painter.setPen(palette().color(isEnabled() ? QPalette::Active : QPalette::Disabled, QPalette::WindowText));
        painter.drawText(QRect(52, 0, qMax(0, width() - 52), height()),
                         Qt::AlignLeft | Qt::AlignVCenter, text());
        if (hasFocus()) {
            QPen pen(palette().color(QPalette::Highlight));
            pen.setStyle(Qt::DashLine);
            painter.setPen(pen);
            painter.setBrush(Qt::NoBrush);
            painter.drawRoundedRect(rect().adjusted(0, 0, -1, -1), 3, 3);
        }
    }
};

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
static QFrame *panel(const QString &title, QWidget *content, QWidget *parent = nullptr)
{
    auto *frame = new QFrame(parent);
    frame->setObjectName("panel");

    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(14, 10, 14, 12);
    layout->setSpacing(10);

    // Compact section header: cyan accent, clear title and a muted protocol badge.
    QStringList parts = title.split(" · ", Qt::SkipEmptyParts);
    QString heading = parts.isEmpty() ? title : parts.takeFirst();
    if (heading == "MCU_Status1" && !parts.isEmpty())
        heading += " · " + parts.takeFirst();
    const QString badgeText = parts.join("  ·  ");

    auto *header = new QWidget(frame);
    header->setObjectName("panelHeader");
    header->setFixedHeight(28);
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(0, 0, 0, 7);
    headerLayout->setSpacing(8);

    auto *accent = new QFrame(header);
    accent->setObjectName("panelAccent");
    accent->setFixedSize(3, 14);
    headerLayout->addWidget(accent);

    auto *headingLabel = new QLabel(heading, header);
    headingLabel->setObjectName("panelTitle");
    headerLayout->addWidget(headingLabel);

    if (!badgeText.isEmpty()) {
        auto *badge = new QLabel(badgeText, header);
        badge->setObjectName("panelBadge");
        headerLayout->addWidget(badge);
    }
    headerLayout->addStretch(1);
    layout->addWidget(header, 0);

    if (content) {
        content->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        layout->addWidget(content, 1);
    }
    return frame;
}
MainWindow::MainWindow(QWidget *parent):QMainWindow(parent)
{
    // Read optional UI features from the config file beside the executable.
    // If the file/key is missing or invalid, keep the simulator button visible
    // to preserve the previous default behavior.
    QSettings featureSettings(QCoreApplication::applicationDirPath() + "/config/config.ini",
                              QSettings::IniFormat);
    bool showSimulationButton = true;
    if (featureSettings.contains("Features/ShowSimulationButton")) {
        const QString value = featureSettings.value("Features/ShowSimulationButton")
                                  .toString().trimmed().toLower();
        if (value == "true" || value == "1" || value == "yes" || value == "on") {
            showSimulationButton = true;
        } else if (value == "false" || value == "0" || value == "no" || value == "off") {
            showSimulationButton = false;
        }
    }

    setWindowTitle("新能源汽车驱动电机调试软件");resize(1500,920);setMinimumSize(1100,720);
    // Fault occurrence counts are retained locally across application restarts.
    QSettings faultSettings("JYFFF96", "MotorDebuggingSoftware");
    faultSettings.beginGroup("FaultOccurrenceCounts");
    for (const QString &key : faultSettings.childKeys()) {
        bool ok = false;
        const int code = key.toInt(&ok);
        if (ok) faultOccurrenceCounts_[code] = faultSettings.value(key).toULongLong();
    }
    faultSettings.endGroup();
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
if (showSimulationButton) {
        simulationButton_=new QPushButton("▶ 启动模拟");
        simulationButton_->setObjectName("simulationButton");
        simulationButton_->setCursor(Qt::PointingHandCursor);
        simulationButton_->setFixedHeight(30);
        th->addWidget(simulationButton_);
        connect(simulationButton_,&QPushButton::clicked,this,&MainWindow::toggleSimulation);
    }
    rv->addWidget(top);
    pages_=new QStackedWidget;pages_->setContentsMargins(18,16,18,18);pages_->addWidget(buildDashboard());pages_->addWidget(buildWavePage());pages_->addWidget(buildCanPage());pages_->addWidget(buildFaultPage());pages_->addWidget(buildProtocolPage());rv->addWidget(pages_,1);
    applyStyle();connect(&adapter_,&CanAdapter::framesReceived,this,&MainWindow::onFrames);
    connect(&waveTimer_,&QTimer::timeout,this,&MainWindow::updateWave);waveTimer_.start(100);
    simulationTimer_.setInterval(10);
    connect(&simulationTimer_,&QTimer::timeout,this,&MainWindow::generateSimulationFrames);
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
    #simulationButton{background:#123b35;border:1px solid #287c68;color:#8ff0c8;font-weight:700;padding:5px 14px;border-radius:6px}
    #simulationButton:hover{background:#185044;border-color:#45b994}
    #frameFilterButton{background:#0d1523;border:1px solid #213047;border-radius:6px;color:#8296b2;padding:5px 10px;font-size:8pt}
    #frameFilterButton:hover{border-color:#42718c;color:#d4efff}
    #frameFilterButton:checked{background:#123041;border:1px solid #2b7893;color:#6bdcf5;font-weight:700}

    #panel{background:#101827;border:1px solid #1d2a3d;border-radius:10px}
    #panelHeader{background:transparent;border-bottom:1px solid #1d2a3d}
    #panelAccent{background:#63d7ee;border-radius:1px}
    #panelTitle{background:transparent;font-size:10pt;font-weight:700;color:#e9f3ff;padding:0;border:0}
    #panelBadge{background:#0d1522;border:1px solid #1c2a3d;border-radius:4px;color:#7188a8;font-size:7.5pt;padding:2px 6px}
    #pillSystem,#pillEnable,#pillMode,#pillBrake,#pillFault,#pillLimit{background:#101c28;border:1px solid #23394b;border-radius:15px;padding:6px 10px;font-size:8pt;color:#9fb5cf}
    #gaugeCard{background:#0e1623;border:1px solid #1c2b3e;border-radius:10px}
    #electricalCell{background:#101b2a;border:1px solid #1d2d42}
    #electricalName{background:transparent;color:#9eb4d0;font-size:8pt}
    #electricalUnit{background:transparent;color:#7188a8;font-size:8pt}
    #electricalRange{background:transparent;color:#617895;font-size:7pt}
    #electricalBar0{background:#f0c94d;border-radius:2px;max-width:42px}
    #electricalBar1{background:#55d6a2;border-radius:2px;max-width:70px}
    #electricalBar2{background:#55d6a2;border-radius:2px;max-width:48px}
    #electricalBar3{background:#d879b4;border-radius:2px;max-width:90px}
    #statusBitCard{background:#122230;border:1px solid #294457;border-radius:7px}
    #statusBitReserved{background:#0d1521;border:1px solid #1b293b;border-radius:7px}
    #statusBitCaption{background:transparent;color:#7188a8;font-size:7pt}
    #statusBitValue0,#statusBitValue1,#statusBitValue2,#statusBitValue3,#statusBitValue4{background:transparent}
    #statusDetailName{background:transparent;color:#91a8c5;font-size:8pt}
    #subtleLine{color:#1b293b;background:#1b293b;max-height:1px}
    #trainingTip{background:#0e1724;border:1px solid #1d2b3f;border-radius:7px}
    #trainingTipTitle{background:transparent;color:#83b9dc;font-size:8pt;font-weight:700}
    #trainingTipText{background:transparent;color:#7188a8;font-size:7.5pt}
    #waveTab{background:#0d1523;border:1px solid #213047;border-radius:6px;color:#8a9fbb;padding:4px 10px;font-size:8pt}
    #waveTab:hover{border-color:#42718c;color:#d4efff}
    #wavePlot{background:#0b121e;border:1px solid #1b2b40;border-radius:7px}
    #waveStats{background:transparent;color:#dce9fa;font-size:9pt;font-weight:700}
    #waveSource{background:transparent;color:#7088a6;font-size:8pt}


    #metricValue{font-size:21pt;font-weight:700;color:#eff6ff}
    #muted{color:#7188a8;font-size:8pt}
    QPushButton{background:#172438;border:1px solid #2a3d56;border-radius:5px;padding:7px 12px;color:#dce7f8}
    QPushButton:hover{border-color:#55c8e7;color:#6bd7f3}
    QPushButton:disabled{color:#58677c;background:#101827}
    #primaryButton{background:#1b7895;border-color:#2d9fbd;color:white;font-weight:700}
    QLineEdit,QSpinBox,QComboBox,QPlainTextEdit{background:#0b1220;border:1px solid #26364c;border-radius:4px;padding:6px;color:#dce7f8;selection-background-color:#1b7895}
    QTableWidget{background:#0d1522;alternate-background-color:#111c2c;gridline-color:#1e2b3e;border:1px solid #1d2a3d}
    QHeaderView::section{background:#172235;color:#8fa6c4;border:0;padding:7px}
    QCheckBox{spacing:7px;color:#a9bdd8} QPushButton#modeButton{padding:7px 12px;border:1px solid #26364b;border-radius:7px;background:#111a29;color:#91a6c2;} QPushButton#modeButton:checked{background:#173849;border:1px solid #329bb4;color:#55c9e3;font-weight:700;} QFrame#bitCell{border:1px solid #25354a;border-radius:6px;background:#101827;} QLabel#bitValue{color:#65cce5;font-weight:700;} QLabel#commandFieldTitle{font-weight:700;color:#e2eaf6;} QLabel#commandCurrent{color:#59c7df;font-weight:700;} QLineEdit#rawCanData{font-family:Consolas,monospace;font-size:18px;font-weight:700;letter-spacing:2px;color:#5bcbe4;padding:10px;border:1px solid #2b3b52;border-radius:8px;background:#0b1320;}
    QTabWidget::pane{border:1px solid #24354b}
    QScrollBar:vertical{background:#0b1220;width:10px}
    QScrollBar::handle:vertical{background:#2b3d55;border-radius:4px}
    )");
}
QWidget *MainWindow::buildDashboard()
{
    auto *page = new QWidget;
    auto *root = new QVBoxLayout(page);
    root->setContentsMargins(2, 0, 2, 0);
    root->setSpacing(12);

    // Top status capsules
    auto *statusRow = new QHBoxLayout;
    statusRow->setSpacing(8);
    auto addStatus = [statusRow](const QString &name, const QString &text, const QString &color) {
        auto *pill = new QLabel(QString("●  %1：%2").arg(name, text));
        pill->setObjectName("dashboardStatusPill");
        pill->setStyleSheet(QString("color:%1;").arg(color));
        statusRow->addWidget(pill);
        return pill;
    };
    auto *systemPill = addStatus("MCU 系统状态", "等待数据", "#55d6a2");
    systemPill->setObjectName("pillSystem");
    auto *enablePill = addStatus("使能状态", "未使能", "#55d6a2");
    enablePill->setObjectName("pillEnable");
    auto *modePill = addStatus("驱动模式（上报）", "速度", "#69c8ef");
    modePill->setObjectName("pillMode");
    auto *brakePill = addStatus("电磁刹", "未知", "#55d6a2");
    brakePill->setObjectName("pillBrake");
    auto *faultPill = addStatus("故障", "无", "#55d6a2");
    faultPill->setObjectName("pillFault");
    auto *limitPill = addStatus("限功率", "无", "#55d6a2");
    limitPill->setObjectName("pillLimit");
    statusRow->addStretch(1);
    root->addLayout(statusRow);

    // Main row: four gauges and electrical parameters
    auto *mainRow = new QHBoxLayout;
    mainRow->setSpacing(12);

    auto *gaugeGrid = new QGridLayout;
    gaugeGrid->setContentsMargins(8, 8, 8, 8);
    gaugeGrid->setHorizontalSpacing(10);
    gaugeGrid->setVerticalSpacing(0);
    const QStringList gaugeTitles = {"实际转速","实际转矩","电机温度","控制器温度"};
    const QStringList gaugeUnits = {"rpm","N·m","°C","°C"};
    const double gaugeMin[] = {0,0,-40,-40};
    const double gaugeMax[] = {30000,1000,205,205};
    for (int i = 0; i < 4; ++i) {
        auto *card = new QFrame;
        card->setObjectName("gaugeCard");
        auto *layout = new QVBoxLayout(card);
        layout->setContentsMargins(5, 5, 5, 5);
        layout->setSpacing(0);
        auto *gauge = new GaugeWidget(gaugeTitles[i], gaugeUnits[i], gaugeMin[i], gaugeMax[i]);
        if (i < 2) gauge->setDirectional(true);
        gauge->setMinimumSize(145, 225);
        gauge->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        gauges_ << gauge;
        layout->addWidget(gauge);
        gaugeGrid->addWidget(card, 0, i);
        gaugeGrid->setColumnStretch(i, 1);
    }
    auto *gaugeContent = new QWidget;
    gaugeContent->setLayout(gaugeGrid);
    auto *gaugePanel = panel("实时仪表  ·  MCU_Status1", gaugeContent);
    gaugePanel->setMinimumHeight(335);
    mainRow->addWidget(gaugePanel, 3);

    auto *electricalGrid = new QGridLayout;
    electricalGrid->setContentsMargins(8, 8, 8, 8);
    electricalGrid->setSpacing(0);
    const QString electricalNames[] = {"母线电压","母线电流","相电流","当前位置"};
    const QString electricalUnits[] = {"V","A","A","cnt"};
    const QString electricalRanges[] = {"0        200 V","-1000        1000 A","0        1000 A","-32768        32767 cnt"};
    const char *electricalIds[] = {"paramVoltage","paramBusCurrent","paramPhaseCurrent","paramPosition"};
    for (int i = 0; i < 4; ++i) {
        auto *cell = new QFrame;
        cell->setObjectName("electricalCell");
        auto *cv = new QVBoxLayout(cell);
        cv->setContentsMargins(12, 12, 12, 12);
        cv->setSpacing(5);
        auto *name = new QLabel(electricalNames[i]);
        name->setObjectName("electricalName");
        auto *value = valueLabel("--");
        value->setObjectName(electricalIds[i]);
        value->setStyleSheet("font-size:22pt;font-weight:700;color:#eff6ff;");
        auto *unit = new QLabel(electricalUnits[i]);
        unit->setObjectName("electricalUnit");
        auto *bar = new QFrame;
        bar->setObjectName(QString("electricalBar%1").arg(i));
        bar->setFixedHeight(4);
        auto *range = new QLabel(electricalRanges[i]);
        range->setObjectName("electricalRange");
        cv->addWidget(name);
        cv->addWidget(value);
        cv->addWidget(unit);
        cv->addWidget(bar);
        cv->addWidget(range);
        electricalGrid->addWidget(cell, i / 2, i % 2);
        paramLabels_[i] = value;
    }
    electricalGrid->setColumnStretch(0, 1);
    electricalGrid->setColumnStretch(1, 1);
    auto *electricalContent = new QWidget;
    electricalContent->setLayout(electricalGrid);
    auto *electricalPanel = panel("电气参数  ·  Status2 / Status3", electricalContent);
    electricalPanel->setMinimumWidth(275);
    electricalPanel->setMinimumHeight(335);
    mainRow->addWidget(electricalPanel, 1);
    root->addLayout(mainRow, 5);

    // Bottom row: decoded Status1 fields and training notes
    auto *bottomRow = new QHBoxLayout;
    bottomRow->setSpacing(12);

    auto *detailContent = new QWidget;
    auto *detailLayout = new QVBoxLayout(detailContent);
    detailLayout->setContentsMargins(8, 4, 8, 4);
    detailLayout->setSpacing(8);
    auto *bitRow = new QHBoxLayout;
    bitRow->setSpacing(7);
    const QString bitNames[] = {"Bit0\n使能","Bit1\n模式","Bit2\n电磁刹","Bit3-4\n系统","Bit5-7\n预留"};
    for (int i = 0; i < 5; ++i) {
        auto *bitCard = new QFrame;
        bitCard->setObjectName(i == 4 ? "statusBitReserved" : "statusBitCard");
        auto *bv = new QVBoxLayout(bitCard);
        bv->setContentsMargins(9, 7, 9, 7);
        bv->setSpacing(2);
        auto *caption = new QLabel(bitNames[i]);
        caption->setObjectName("statusBitCaption");
        auto *value = new QLabel(i == 4 ? "0" : "--");
        value->setObjectName(QString("statusBitValue%1").arg(i));
        value->setStyleSheet("color:#61d2f0;font-weight:700;font-size:11pt;");
        bv->addWidget(caption);
        bv->addWidget(value);
        bitRow->addWidget(bitCard, 1);
    }
    detailLayout->addLayout(bitRow);

    const QString detailNames[] = {"电机温度 MotorTemp","控制器温度 ControlTemp","故障代码 ErrorCode"};
    const char *detailIds[] = {"detailMotorTemp","detailControllerTemp","detailErrorCode"};
    for (int i = 0; i < 3; ++i) {
        auto *row = new QHBoxLayout;
        auto *name = new QLabel(detailNames[i]);
        name->setObjectName("statusDetailName");
        auto *value = new QLabel("--");
        value->setObjectName(detailIds[i]);
        value->setStyleSheet("font-weight:700;color:#eaf3ff;");
        row->addWidget(name);
        row->addSpacing(18);
        row->addWidget(value);
        row->addStretch(1);
        detailLayout->addLayout(row);
        if (i != 2) {
            auto *line = new QFrame;
            line->setFrameShape(QFrame::HLine);
            line->setObjectName("subtleLine");
            detailLayout->addWidget(line);
        }
    }
    auto *detailPanel = panel("MCU_Status1 · 状态位与温度  ·  0x181 · 20 ms", detailContent);
    detailPanel->setMinimumHeight(245);
    bottomRow->addWidget(detailPanel, 1);

    auto *tipsContent = new QWidget;
    auto *tipsLayout = new QVBoxLayout(tipsContent);
    tipsLayout->setContentsMargins(8, 4, 8, 4);
    tipsLayout->setSpacing(7);
    const QString tipTitles[] = {"01  使能回读","02  模式跟随","03  负载与限功率","04  报文溯源"};
    const QString tipTexts[] = {
        "VCU_Enable 由 0 置 1 后，Status1 的 Bit0 回读为 1，电磁刹转为松闸，仪表开始响应指令。",
        "速度模式下设定 SpeedCmd，对比仪表转速与 SpeedFdk 回读；位置模式下观察 PosFdk 逐步趋近 PosCmd。",
        "负载增大时转矩、相电流与温度同步上升；温度达到阈值后 Status2 的限功率位置 1，可在故障诊断页查看。",
        "「报文与指令」页可对照发送帧的原始 DATA 与字段解析，验证 Intel 小端与偏移量的换算。"
    };
    for (int i = 0; i < 4; ++i) {
        auto *tip = new QFrame;
        tip->setObjectName("trainingTip");
        auto *tv = new QVBoxLayout(tip);
        tv->setContentsMargins(10, 7, 10, 7);
        tv->setSpacing(3);
        auto *heading = new QLabel(tipTitles[i]);
        heading->setObjectName("trainingTipTitle");
        auto *body = new QLabel(tipTexts[i]);
        body->setObjectName("trainingTipText");
        body->setWordWrap(true);
        tv->addWidget(heading);
        tv->addWidget(body);
        tipsLayout->addWidget(tip);
    }
    auto *tipsPanel = panel("实训观测要点  ·  教学提示", tipsContent);
    tipsPanel->setMinimumHeight(245);
    bottomRow->addWidget(tipsPanel, 1);
    root->addLayout(bottomRow, 4);

    return page;
}
QWidget *MainWindow::buildWavePage()
{
    auto *page=new QWidget;
    auto *outer=new QVBoxLayout(page);
    outer->setContentsMargins(2,0,2,0);
    outer->setSpacing(0);

    auto *card=new QFrame;
    card->setObjectName("panel");
    card->setMinimumHeight(505);
    auto *cv=new QVBoxLayout(card);
    cv->setContentsMargins(16,10,16,13);
    cv->setSpacing(10);

    auto *headingRow=new QHBoxLayout;
    auto *accent=new QFrame;accent->setObjectName("panelAccent");accent->setFixedSize(3,15);
    waveHeading_=new QLabel("实时波形 · 实际转速");
    waveHeading_->setObjectName("panelTitle");
    auto *period=new QLabel("最近 12 s  ·  100 ms 采样");
    period->setObjectName("panelBadge");
    waveCurrent_=new QLabel("当前 --");
    waveCurrent_->setObjectName("panelBadge");
    headingRow->addWidget(accent);
    headingRow->addWidget(waveHeading_);
    headingRow->addWidget(period);
    headingRow->addStretch();
    headingRow->addWidget(waveCurrent_);
    cv->addLayout(headingRow);

    auto *line=new QFrame;line->setFrameShape(QFrame::HLine);
    line->setStyleSheet("background:#1c2b40;border:0;max-height:1px;");
    cv->addWidget(line);

    auto *tabs=new QHBoxLayout;
    tabs->setSpacing(6);
    auto *buttons=new QButtonGroup(this);
    buttons->setExclusive(true);
    for(int i=0;i<WaveformWidget::metricCount;++i){
        auto *button=new QPushButton(WaveformWidget::metricName(i));
        button->setObjectName("waveTab");
        button->setCheckable(true);
        button->setChecked(i==0);
        button->setFixedHeight(27);
        button->setCursor(Qt::PointingHandCursor);
        waveTabs_.append(button);
        buttons->addButton(button,i);
        tabs->addWidget(button);
        connect(button,&QPushButton::clicked,this,[this,i](){
            wave_->setMetric(i);
            for(int n=0;n<waveTabs_.size();++n){
                const bool selected=n==i;
                waveTabs_[n]->setChecked(selected);
                if(selected)waveTabs_[n]->setStyleSheet(
                    QString("background:#163044;border:1px solid %1;color:%1;font-weight:700;")
                    .arg(WaveformWidget::metricColor(n).name()));
                else waveTabs_[n]->setStyleSheet(QString());
            }
            updateWaveReadout();
        });
    }
    tabs->addStretch(1);
    cv->addLayout(tabs);
    wave_=new WaveformWidget;
    wave_->setObjectName("wavePlot");
    cv->addWidget(wave_,1);

    auto *statsRow=new QHBoxLayout;
    statsRow->setSpacing(20);
    const QString captions[]={"当前","平均","最小","最大"};
    for(int i=0;i<4;++i){
        waveStats_[i]=new QLabel(captions[i]+"  --");
        waveStats_[i]->setObjectName("waveStats");
        statsRow->addWidget(waveStats_[i]);
    }
    statsRow->addStretch();
    cv->addLayout(statsRow);

    waveSource_=new QLabel;
    waveSource_->setObjectName("waveSource");
    waveSource_->setWordWrap(true);
    cv->addWidget(waveSource_);

    outer->addWidget(card,0);
    outer->addStretch(1);
    waveTabs_.first()->setStyleSheet(
        QString("background:#163044;border:1px solid %1;color:%1;font-weight:700;")
        .arg(WaveformWidget::metricColor(0).name()));
    updateWaveReadout();
    return page;
}
QWidget *MainWindow::buildCanPage()
{
    auto *p=new QWidget;auto *v=new QVBoxLayout(p);
    auto *monitorContent=new QWidget;
    auto *monitorLayout=new QVBoxLayout(monitorContent);
    monitorLayout->setContentsMargins(0,0,0,0);
    monitorLayout->setSpacing(8);
    auto *filterRow=new QHBoxLayout;
    filterRow->setContentsMargins(0,0,0,0);
    filterRow->addStretch(1);
    auto *filterGroup=new QButtonGroup(this);
    filterGroup->setExclusive(true);
    const QStringList filterNames={"全部","Status1","Status2","Status3","Command"};
    for(int i=0;i<filterNames.size();++i){
        auto *button=new QPushButton(filterNames[i]);
        button->setObjectName("frameFilterButton");
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        button->setMinimumWidth(58);
        button->setChecked(i==0);
        filterGroup->addButton(button,i);
        filterRow->addWidget(button);
    }
    connect(filterGroup,qOverload<int>(&QButtonGroup::idClicked),this,[this](int id){
        currentFrameFilter_=id;
        refreshFrameTable();
    });
    monitorLayout->addLayout(filterRow);
    frameTable_=new QTableWidget(0,6);
    frameTable_->setHorizontalHeaderLabels({"时间戳","方向","帧类型","CAN ID","DATA[0..7]","解析（协议字段）"});
    frameTable_->horizontalHeader()->setSectionResizeMode(5,QHeaderView::Stretch);
    frameTable_->horizontalHeader()->setSectionResizeMode(0,QHeaderView::ResizeToContents);
    frameTable_->setAlternatingRowColors(true);
    frameTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    frameTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    frameTable_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    monitorLayout->addWidget(frameTable_,1);
    v->addWidget(panel("CAN 报文监视 · Intel 小端 · 8 Bytes",monitorContent),3);
    auto *commandRoot=new QWidget;
    auto *rootLayout=new QVBoxLayout(commandRoot);rootLayout->setContentsMargins(0,0,0,0);rootLayout->setSpacing(10);
    auto *sendRow=new QHBoxLayout;
    rawId_=new QLineEdit("201");rawId_->setMaximumWidth(110);
    sendPeriod_=new QSpinBox;sendPeriod_->setButtonSymbols(QAbstractSpinBox::NoButtons);sendPeriod_->setRange(1,60000);sendPeriod_->setValue(20);sendPeriod_->setSuffix(" ms");sendPeriod_->setMaximumWidth(145);
    sendCount_=new QSpinBox;sendCount_->setButtonSymbols(QAbstractSpinBox::NoButtons);sendCount_->setRange(0,1000000);sendCount_->setValue(0);sendCount_->setMaximumWidth(145);
    periodicSend_=new ToggleSwitch("周期发送");periodicSend_->setObjectName("toggleSwitch");
    auto *sendOnce=new QPushButton("发送报文");sendOnce->setObjectName("primaryButton");
    sentCountLabel_=new QLabel("已发送 0 次");sentCountLabel_->setObjectName("muted");
    sendRow->addWidget(new QLabel("帧 ID 0x"));sendRow->addWidget(rawId_);sendRow->addSpacing(8);
    sendRow->addWidget(new QLabel("发送周期"));sendRow->addWidget(sendPeriod_);sendRow->addSpacing(8);
    sendRow->addWidget(new QLabel("发送次数"));sendRow->addWidget(sendCount_);sendRow->addWidget(new QLabel("次  0 = 不限"));
    sendRow->addWidget(periodicSend_);sendRow->addStretch(1);sendRow->addWidget(sentCountLabel_);sendRow->addWidget(sendOnce);
    rootLayout->addLayout(sendRow);
    auto *body=new QHBoxLayout;body->setSpacing(18);
    auto *left=new QWidget;auto *leftLayout=new QVBoxLayout(left);leftLayout->setContentsMargins(0,0,0,0);leftLayout->setSpacing(10);
    auto *flagsRow=new QHBoxLayout;
    enableCommand_=new ToggleSwitch("使能 Bit0");enableCommand_->setObjectName("toggleSwitch");
    driveMode_=new QComboBox;driveMode_->addItems({"扭矩控制","速度控制","位置控制"});driveMode_->setVisible(false);
    driveModeButtons_=new QButtonGroup(this);driveModeButtons_->setExclusive(true);
    auto *modeBox=new QWidget;auto *modeLayout=new QHBoxLayout(modeBox);modeLayout->setContentsMargins(0,0,0,0);modeLayout->setSpacing(4);
    const QStringList modeNames={"0 扭矩控制","1 速度控制","2 位置控制"};
    for(int i=0;i<modeNames.size();++i){auto *b=new QPushButton(modeNames[i]);b->setCheckable(true);b->setObjectName("modeButton");driveModeButtons_->addButton(b,i);modeLayout->addWidget(b);}
    locateCommand_=new ToggleSwitch("定位 Bit3");locateCommand_->setObjectName("toggleSwitch");
    flagsRow->addWidget(enableCommand_);flagsRow->addWidget(modeBox);flagsRow->addWidget(locateCommand_);flagsRow->addStretch(1);leftLayout->addLayout(flagsRow);
    auto *bitsRow=new QHBoxLayout;bitsRow->setSpacing(5);
    for(int bit=7;bit>=0;--bit){auto *cell=new QFrame;cell->setObjectName("bitCell");auto *cl=new QVBoxLayout(cell);cl->setContentsMargins(7,4,7,4);cl->setSpacing(0);auto *name=new QLabel(QString("B%1").arg(bit));name->setObjectName("muted");auto *value=new QLabel("0");value->setAlignment(Qt::AlignCenter);value->setObjectName("bitValue");cl->addWidget(name);cl->addWidget(value);commandBitLabels_[bit]=value;bitsRow->addWidget(cell);}
    leftLayout->addLayout(bitsRow);
    torque_=new QDoubleSpinBox;torque_->setButtonSymbols(QAbstractSpinBox::NoButtons);torque_->setRange(-1000.0,1000.0);torque_->setDecimals(1);torque_->setSingleStep(0.1);torque_->setSuffix(" N·m");torque_->setMinimumWidth(130);
    torqueSlider_=new QSlider(Qt::Horizontal);torqueSlider_->setRange(0,20000);torqueSlider_->setValue(10000);
    speed_=new QSpinBox;speed_->setButtonSymbols(QAbstractSpinBox::NoButtons);speed_->setRange(-30000,30000);speed_->setSuffix(" rpm");speed_->setMinimumWidth(130);
    speedSlider_=new QSlider(Qt::Horizontal);speedSlider_->setRange(0,60000);speedSlider_->setValue(31200);
    position_=new QSpinBox;position_->setButtonSymbols(QAbstractSpinBox::NoButtons);position_->setRange(-32768,32767);position_->setSuffix(" cnt");position_->setMinimumWidth(130);
    positionSlider_=new QSlider(Qt::Horizontal);positionSlider_->setRange(0,65535);positionSlider_->setValue(32768);
    auto addValueRow=[&](const QString &title,const QString &scale,QSlider *slider,QWidget *spin,const QString &initial,const QString &note){
        auto *wrap=new QWidget;auto *vl=new QVBoxLayout(wrap);vl->setContentsMargins(0,5,0,5);vl->setSpacing(5);
        auto *head=new QHBoxLayout;auto *name=new QLabel(title);name->setObjectName("commandFieldTitle");auto *detail=new QLabel(scale);detail->setObjectName("muted");auto *current=new QLabel(initial);current->setObjectName("commandCurrent");
        head->addWidget(name);head->addWidget(detail);head->addStretch(1);head->addWidget(current);
        auto *controls=new QHBoxLayout;controls->addWidget(slider,1);controls->addWidget(spin);
        auto *hint=new QLabel(note);hint->setObjectName("muted");hint->setWordWrap(true);
        vl->addLayout(head);vl->addLayout(controls);vl->addWidget(hint);leftLayout->addWidget(wrap);return current;
    };
    torqueCurrent_=addValueRow("转矩指令 TorqueCmd","B1–2 · 0.1 N·m/bit · 偏移 -1000",torqueSlider_,torque_,"0.0 N·m","-1000～1000 N·m，正转矩前进，负转矩后退。");
    speedCurrent_=addValueRow("转速指令 SpeedCmd","B3–4 · 1 rpm/bit · 偏移 -30000",speedSlider_,speed_,"1200 rpm","-30000～30000 rpm，正转速前进，负转速后退。");
    positionCurrent_=addValueRow("位置指令 PosCmd","B5–6 · 1 cnt/bit · 偏移 -32768",positionSlider_,position_,"0 cnt","一机械周 1000；正前方 0，左转 90° 为 -250，右转 90° 为 250。");
    auto *positionPresets=new QHBoxLayout;positionPresets->setSpacing(8);
    const QList<QPair<QString,int>> positionOptions={{"左转 90°（-250）",-250},{"正前方（0）",0},{"右转 90°（250）",250}};
    for(const auto &option:positionOptions){
        auto *button=new QPushButton(option.first);button->setObjectName("modeButton");button->setCursor(Qt::PointingHandCursor);
        connect(button,&QPushButton::clicked,this,[this,value=option.second](){position_->setValue(value);});
        positionPresets->addWidget(button);
    }
    positionPresets->addStretch(1);leftLayout->addLayout(positionPresets);
    leftLayout->addStretch(1);
    auto *right=new QWidget;auto *rightLayout=new QVBoxLayout(right);rightLayout->setContentsMargins(0,0,0,0);rightLayout->setSpacing(8);
    auto *dataHead=new QHBoxLayout;dataHead->addWidget(new QLabel("报文数据 DATA · 可编辑（8 Bytes / 十六进制）"));dataHead->addStretch(1);
    commandPreview_=new QLabel("参数修改自动换算");commandPreview_->setObjectName("muted");dataHead->addWidget(commandPreview_);rightLayout->addLayout(dataHead);
    rawData_=new QLineEdit("03 10 27 E0 79 00 80 00");rawData_->setObjectName("rawCanData");rawData_->setPlaceholderText("例如：03 10 27 E0 79 00 80 00");rightLayout->addWidget(rawData_);
    commandDecodeTable_=new QTableWidget(5,4);commandDecodeTable_->setHorizontalHeaderLabels({"字节","字段","原始值","物理值"});
    commandDecodeTable_->horizontalHeader()->setSectionResizeMode(3,QHeaderView::Stretch);commandDecodeTable_->horizontalHeader()->setSectionResizeMode(0,QHeaderView::ResizeToContents);
    commandDecodeTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);commandDecodeTable_->setSelectionMode(QAbstractItemView::NoSelection);commandDecodeTable_->verticalHeader()->setVisible(false);commandDecodeTable_->setMaximumHeight(255);rightLayout->addWidget(commandDecodeTable_);
    auto *note=new QLabel("编辑 DATA 后按回车，即按 VCU1_Command 协议反向解析左侧参数；发送时使用当前 DATA。");note->setObjectName("muted");note->setWordWrap(true);rightLayout->addWidget(note);rightLayout->addStretch(1);
    body->addWidget(left,5);body->addWidget(right,5);rootLayout->addLayout(body,1);v->addWidget(panel("报文发送 · 双向编辑",commandRoot),1);
    auto updateFromParameters=[this](){if(!syncingCommandFields_)syncCommandDataFromParameters();};
    connect(torque_,qOverload<double>(&QDoubleSpinBox::valueChanged),this,[this,updateFromParameters](double value){QSignalBlocker b(torqueSlider_);torqueSlider_->setValue(qRound((value+1000.0)*10.0));updateFromParameters();});
    connect(torqueSlider_,&QSlider::valueChanged,this,[this](int value){if(syncingCommandFields_)return;QSignalBlocker b(torque_);torque_->setValue(value/10.0-1000.0);syncCommandDataFromParameters();});
    connect(speed_,qOverload<int>(&QSpinBox::valueChanged),this,[this,updateFromParameters](int value){QSignalBlocker b(speedSlider_);speedSlider_->setValue(value+30000);updateFromParameters();});
    connect(speedSlider_,&QSlider::valueChanged,this,[this](int value){if(syncingCommandFields_)return;QSignalBlocker b(speed_);speed_->setValue(value-30000);syncCommandDataFromParameters();});
    connect(position_,qOverload<int>(&QSpinBox::valueChanged),this,[this,updateFromParameters](int value){QSignalBlocker b(positionSlider_);positionSlider_->setValue(value+32768);updateFromParameters();});
    connect(positionSlider_,&QSlider::valueChanged,this,[this](int value){if(syncingCommandFields_)return;QSignalBlocker b(position_);position_->setValue(value-32768);syncCommandDataFromParameters();});
    connect(driveModeButtons_,qOverload<int>(&QButtonGroup::idClicked),this,[this](int id){driveMode_->setCurrentIndex(id);syncCommandDataFromParameters();});
    connect(driveMode_,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int id){if(driveModeButtons_&&driveModeButtons_->button(id))driveModeButtons_->button(id)->setChecked(true);if(!syncingCommandFields_)syncCommandDataFromParameters();});
    connect(enableCommand_,&QCheckBox::toggled,this,[updateFromParameters](bool){updateFromParameters();});
    connect(locateCommand_,&QCheckBox::toggled,this,[updateFromParameters](bool){updateFromParameters();});
    connect(rawData_,&QLineEdit::editingFinished,this,[this](){QString error;if(!syncCommandParametersFromData(&error))commandPreview_->setText("DATA 未同步："+error);});
    connect(rawId_,&QLineEdit::editingFinished,this,[this](){const QString id=rawId_->text().trimmed();if(id.compare("201",Qt::CaseInsensitive)==0||id.compare("0x201",Qt::CaseInsensitive)==0){QString error;if(!syncCommandParametersFromData(&error))commandPreview_->setText("DATA 未同步："+error);}else commandPreview_->setText("当前 ID 非 0x201，参数区不参与解析");});
    connect(sendOnce,&QPushButton::clicked,this,&MainWindow::sendCommand);
    connect(periodicSend_,&QCheckBox::toggled,this,&MainWindow::togglePeriodicSend);
    connect(&commandTimer_,&QTimer::timeout,this,&MainWindow::sendPeriodicCommand);
    syncCommandParametersFromData();
    logView_=new QPlainTextEdit;logView_->setReadOnly(true);logView_->setMaximumBlockCount(200);v->addWidget(panel("操作日志",logView_),1);
    return p;
}
QWidget *MainWindow::buildFaultPage()
{
    auto *page = new QWidget;
    auto *root = new QVBoxLayout(page);
    root->setContentsMargins(2, 2, 2, 2);
    root->setSpacing(12);

    auto *summary = new QWidget;
    auto *summaryLayout = new QHBoxLayout(summary);
    summaryLayout->setContentsMargins(0, 0, 0, 0);
    summaryLayout->setSpacing(10);
    auto makeSummaryCard = [summary](const QString &title, const QString &badge,
                                    QLabel **valueOut, const QString &accent) {
        auto *card = new QFrame(summary);
        card->setObjectName("faultSummaryCard");
        card->setStyleSheet(QString("QFrame#faultSummaryCard{background:#101827;border:1px solid #1d2b3e;border-left:3px solid %1;border-radius:8px;}").arg(accent));
        auto *layout = new QVBoxLayout(card);
        layout->setContentsMargins(12, 8, 12, 8);
        layout->setSpacing(3);
        auto *top = new QHBoxLayout;
        auto *name = new QLabel(title);
        name->setStyleSheet("color:#8298b7;font-size:9pt;background:transparent;border:0;");
        auto *tag = new QLabel(badge);
        tag->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        tag->setStyleSheet("color:#526985;font-size:8pt;background:transparent;border:0;");
        top->addWidget(name);
        top->addStretch();
        top->addWidget(tag);
        layout->addLayout(top);
        auto *value = new QLabel("--");
        value->setStyleSheet("color:#edf4ff;font-size:20pt;font-weight:700;background:transparent;border:0;");
        layout->addWidget(value);
        *valueOut = value;
        return card;
    };
    summaryLayout->addWidget(makeSummaryCard("故障代码", "Status1 · Byte7", &faultCodeValueLabel_, "#ed7777"), 1);
    summaryLayout->addWidget(makeSummaryCard("系统状态", "Status1 · Bit3-4", &systemStateValueLabel_, "#62cde8"), 1);
    summaryLayout->addWidget(makeSummaryCard("限功率位", "Status2 · Bit48-Bit60", &limitCountValueLabel_, "#f0c34e"), 1);
    summaryLayout->addWidget(makeSummaryCard("变化记录", "本地", &faultHistoryCountLabel_, "#a68cf5"), 1);
    root->addWidget(summary);

    auto *faultGrid = new QWidget;
    auto *faultGridLayout = new QGridLayout(faultGrid);
    faultGridLayout->setContentsMargins(2, 2, 2, 2);
    faultGridLayout->setHorizontalSpacing(8);
    faultGridLayout->setVerticalSpacing(6);
    faultGridLayout->setAlignment(Qt::AlignTop);
    // Keep six rows tightly packed instead of stretching them with panel height.
    faultGrid->setFixedHeight(6 * 36 + 5 * 6 + 4);
    const int codes[] = {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,20,21,22,23,27,29,35,37,40,41};
    for (int i = 0; i < int(sizeof(codes) / sizeof(codes[0])); ++i) {
        const int code = codes[i];
        auto *card = new QFrame;
        card->setObjectName("faultCodeCard");
        card->setFixedHeight(36);
        card->setStyleSheet("QFrame#faultCodeCard{background:#101827;border:1px solid #223148;border-radius:6px;}");
        auto *row = new QHBoxLayout(card);
        row->setContentsMargins(8, 3, 8, 3);
        auto *label = new QLabel(QString("0x%1   %2").arg(code, 2, 16, QChar('0')).toUpper().arg(MotorProtocol::faultName(code)));
        label->setObjectName("faultCodeCardLabel");
        label->setStyleSheet("color:#8fa6c5;font-size:8pt;background:transparent;border:0;");
        row->addWidget(label, 1);
        auto *countLabel = new QLabel("0 次");
        countLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        countLabel->setMinimumWidth(42);
        countLabel->setStyleSheet("color:#617895;font-size:7.5pt;background:transparent;border:0;");
        row->addWidget(countLabel, 0);
        faultCodeCards_.append(label);
        faultCodeCountLabels_.append(countLabel);
        faultGridLayout->addWidget(card, i / 5, i % 5);
    }
    auto *faultPanel = panel("故障代码表 · Status1 / Byte7", faultGrid);
    faultPanel->setFixedHeight(320);
    root->addWidget(faultPanel);

    auto *lower = new QHBoxLayout;
    lower->setSpacing(12);
    auto *limitContent = new QWidget;
    auto *limitGrid = new QGridLayout(limitContent);
    limitGrid->setContentsMargins(2, 2, 2, 2);
    limitGrid->setHorizontalSpacing(7);
    limitGrid->setVerticalSpacing(9);
    limitGrid->setAlignment(Qt::AlignTop);
    const QString limitNames[] = {
        "电机过温限功率", "控制器过温限功率", "过压限功率", "欠压限功率",
        "相电流限功率", "母线电流限功率", "超速限速", "过载限幅",
        "功率超限限功率", "控制器温度传感器损坏限功率",
        "电机温度传感器损坏限功率", "母线电流传感器故障", "通讯故障"
    };
    for (int i = 0; i < 13; ++i) {
        auto *card = new QFrame;
        card->setObjectName("limitBitCard");
        card->setFixedHeight(42);
        card->setStyleSheet("QFrame#limitBitCard{background:#101827;border:1px solid #223148;border-radius:6px;}");
        auto *row = new QHBoxLayout(card);
        row->setContentsMargins(8, 3, 8, 3);
        auto *label = new QLabel(QString("Bit%1   %2   ·   --").arg(48 + i).arg(limitNames[i]));
        label->setObjectName("limitBitCardLabel");
        label->setStyleSheet("color:#8fa6c5;font-size:8pt;background:transparent;border:0;");
        label->setWordWrap(true);
        row->addWidget(label, 1);
        limitBitCards_.append(label);
        limitGrid->addWidget(card, i / 3, i % 3);
    }
    lower->addWidget(panel("限功率/保护状态位 · Status2 / Bit48-Bit60", limitContent), 1);

    auto *historyContent = new QWidget;
    auto *historyLayout = new QVBoxLayout(historyContent);
    historyLayout->setContentsMargins(0, 0, 0, 0);
    faultHistoryTable_ = new QTableWidget(0, 4);
    faultHistoryTable_->setHorizontalHeaderLabels({"时间", "代码变化", "故障说明", "状态"});
    faultHistoryTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    faultHistoryTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    faultHistoryTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    faultHistoryTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    faultHistoryTable_->verticalHeader()->setVisible(false);
    faultHistoryTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    faultHistoryTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    faultHistoryTable_->setAlternatingRowColors(true);
    faultHistoryTable_->setMinimumHeight(190);
    historyLayout->addWidget(faultHistoryTable_);
    lower->addWidget(panel("故障变化记录 · ErrorCode 跳变", historyContent), 1);
    // Give the remaining vertical space to the two lower panels and history table.
    root->addLayout(lower, 1);

    auto *hint = new QLabel("故障代码来自 Status1 Byte7；右侧次数为各故障码累计发生次数，同一故障持续上报不会重复计数，数据保存在本机；系统状态来自 Status1 Bit3-Bit4；限功率/保护状态来自 Status2 Bit48-Bit60。变化记录最多保留 100 条。");
    hint->setWordWrap(true);
    hint->setStyleSheet("color:#7188a8;font-size:8pt;padding:2px 4px;");
    root->addWidget(hint);
    return page;
}
QWidget *MainWindow::buildProtocolPage()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(2, 2, 2, 2);
    layout->setSpacing(12);

    auto *protocolNotes = new QLabel(
        "Intel 小端（低字节在前）     |     故障位：0 正常 / 1 故障     |     预留字节填 00H     |     总线 250 kbit/s（按设备配置核实）");
    protocolNotes->setObjectName("muted");
    protocolNotes->setMinimumHeight(26);
    layout->addWidget(panel("协议要点 · V5.2 / 2022.06.30", protocolNotes));

    auto *idTable = new QTableWidget(0, 4);
    idTable->setObjectName("protocolIdTable");
    idTable->setHorizontalHeaderLabels({"帧名", "ID 规则", "当前 ID（NodeId = 1）", "方向 / 周期"});
    idTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    idTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    idTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    idTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    idTable->verticalHeader()->setVisible(false);
    idTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    idTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    idTable->setAlternatingRowColors(true);
    const QString idRows[][4] = {
        {"指令帧 VCU1_Command", "0x200 + NodeId", "0x201", "VCU → MCU · 20 ms"},
        {"状态帧 MCU_Status1",  "0x180 + NodeId", "0x181", "MCU → VCU · 20 ms"},
        {"状态帧 MCU_Status2",  "0x280 + NodeId", "0x281", "MCU → VCU · 100 ms"},
        {"状态帧 MCU_Status3",  "0x380 + NodeId", "0x381", "MCU → VCU · 10 ms"}
    };
    for (const auto &row : idRows) {
        int index = idTable->rowCount();
        idTable->insertRow(index);
        for (int column = 0; column < 4; ++column)
            idTable->setItem(index, column, new QTableWidgetItem(row[column]));
        idTable->setRowHeight(index, 31);
    }
    idTable->setFixedHeight(4 * 31 + idTable->horizontalHeader()->height() + 4);
    layout->addWidget(panel("帧 ID 分配 · NodeId = 1", idTable));

    auto *fields = new QTableWidget(0, 4);
    fields->setObjectName("protocolFieldTable");
    fields->setHorizontalHeaderLabels({"字节 / 位", "字段", "长度 / 精度", "范围 / 定义"});
    fields->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    fields->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    fields->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    fields->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    fields->verticalHeader()->setVisible(false);
    fields->setEditTriggers(QAbstractItemView::NoEditTriggers);
    fields->setSelectionBehavior(QAbstractItemView::SelectRows);
    fields->setAlternatingRowColors(true);
    fields->setWordWrap(false);

    auto appendSection = [fields](const QString &title, const QString &metadata) {
        int row = fields->rowCount();
        fields->insertRow(row);
        fields->setSpan(row, 0, 1, 4);
        auto *item = new QTableWidgetItem(title + "    " + metadata);
        item->setFlags(Qt::ItemIsEnabled);
        item->setForeground(QColor("#6ad2e9"));
        item->setBackground(QColor("#192536"));
        QFont font = item->font();
        font.setBold(true);
        item->setFont(font);
        fields->setItem(row, 0, item);
        fields->setRowHeight(row, 33);
    };
    auto appendField = [fields](const QString &location, const QString &name,
                                const QString &specification, const QString &meaning) {
        int row = fields->rowCount();
        fields->insertRow(row);
        const QString values[] = {location, name, specification, meaning};
        for (int column = 0; column < 4; ++column)
            fields->setItem(row, column, new QTableWidgetItem(values[column]));
        fields->setRowHeight(row, 31);
    };

    appendSection("指令 VCU1_Command", "0x201 · 20 ms");
    appendField("B0 Bit0",   "使能",       "1 bit",                  "0 禁止 / 1 使能");
    appendField("B0 Bit1–2", "DriveMode",  "2 bit",                  "0 扭矩 / 1 速度 / 2 位置");
    appendField("B0 Bit3",   "LocateCmd",  "1 bit",                  "0 / 1");
    appendField("B1–2",      "TorqueCmd",  "16 bit · 0.1 N·m/bit",  "-1000 ～ 1000 N·m，偏移 -1000");
    appendField("B3–4",      "SpeedCmd",   "16 bit · 1 rpm/bit",    "-30000 ～ 30000 rpm，偏移 -30000");
    appendField("B5–6",      "PosCmd",     "16 bit · 1 cnt/bit",    "-32768 ～ 32767 cnt，偏移 -32768");
    appendField("B7",        "预留",       "8 bit",                  "00H");

    appendSection("状态 MCU_Status1", "0x181 · 20 ms");
    appendField("B0 Bit0",   "MCU_Enable", "1 bit",                 "0 / 1");
    appendField("B0 Bit1",   "DriveMode",  "1 bit",                 "0 扭矩 / 1 速度");
    appendField("B0 Bit2",   "电磁刹",     "1 bit",                 "0 抱死 / 1 松闸");
    appendField("B0 Bit3–4", "系统状态",   "2 bit",                 "0 自检 / 1 待机 / 2 故障");
    appendField("B1–2",      "TorqueFdk",  "16 bit · 0.1 N·m/bit", "-1000 ～ 1000 N·m，偏移 -1000");
    appendField("B3–4",      "SpeedFdk",   "16 bit · 1 rpm/bit",   "-30000 ～ 30000 rpm，偏移 -30000");
    appendField("B5",        "MotorTemp",  "8 bit · 1 °C/bit",     "-40 ～ 205 °C，偏移 -40");
    appendField("B6",        "ControlTemp","8 bit · 1 °C/bit",    "-40 ～ 205 °C，偏移 -40");
    appendField("B7",        "ErrorCode",  "8 bit",                 "故障码，见故障诊断页面");

    appendSection("状态 MCU_Status2", "0x281 · 100 ms");
    appendField("B0–1",      "Udc",        "16 bit · 0.1 V/bit",    "0 ～ 200 V");
    appendField("B2–3",      "Idc",        "16 bit · 0.1 A/bit",    "-1000 ～ 1000 A，偏移 -1000");
    appendField("B4–5",      "Iphase",     "16 bit · 0.1 A/bit",    "0 ～ 1000 A");
    appendField("B6–7",      "限功率/保护位","16 bit · Bit48–Bit60","低 13 位有效，见故障诊断页面");

    appendSection("状态 MCU_Status3", "0x381 · 10 ms");
    appendField("B0–1",      "PosFdk",     "16 bit · 1 cnt/bit",   "-32768 ～ 32767 cnt，偏移 -32768");
    appendField("B2–7",      "预留",       "48 bit",                 "00H");

    auto *fieldsPanel = panel("字段速查 · 按报文字节顺序", fields);
    fields->setMinimumHeight(340);
    layout->addWidget(fieldsPanel, 1);
    return page;
}
void MainWindow::toggleSimulation()
{
    if(simulationActive_){
        simulationTimer_.stop();
        simulationActive_=false;
        simulationTick_=0;
        state_=MotorState{};
        freshStatus1_=freshStatus2_=freshStatus3_=false;
        updateDashboard();
        simulationButton_->setText("▶ 启动模拟");
        simulationButton_->setStyleSheet(QString());
        appendLog("已停止协议数据模拟");
        return;
    }
    if(adapter_.isConnected()){
        QMessageBox::information(this,"无法启动模拟","当前已连接真实 CAN 设备。\n请先断开设备，再启动模拟，避免真实数据与模拟数据混合。");
        return;
    }
    state_=MotorState{};
    freshStatus1_=freshStatus2_=freshStatus3_=false;
    simulationStartMs_=QDateTime::currentMSecsSinceEpoch();
    simulationTick_=0;
    simulationActive_=true;
    simulationTimer_.start();
    simulationButton_->setText("■ 停止模拟");
    simulationButton_->setStyleSheet("background:#4b2630;border:1px solid #a94f60;color:#ffdce2;font-weight:700;padding:5px 14px;border-radius:6px;");
    appendLog("已启动协议数据模拟（Status1/2/3），数据仅在软件内部模拟接收，不会发送到 CAN 总线");
}
void MainWindow::generateSimulationFrames()
{
    if(!simulationActive_)return;
    const qint64 now=QDateTime::currentMSecsSinceEpoch();
    const double t=double(now-simulationStartMs_)/1000.0;
    QVector<CanFrame> frames;
    auto makeFrame=[&](quint32 baseId){
        CanFrame frame;
        frame.id=baseId+quint32(nodeId_);
        frame.data=QByteArray(8,char(0));
        frame.timestampMs=now;
        return frame;
    };
    if(simulationTick_%2==0){
        CanFrame f=makeFrame(MotorProtocol::status1BaseId);
        const double speed=1200.0+100.0*qSin(t*1.1);
        const double torque=14.5+2.0*qSin(t*1.7);
        const double motorTemp=30.2+0.8*qSin(t*0.18);
        const double controllerTemp=28.1+0.6*qSin(t*0.15+0.7);
        f.data[0]=char(0x0f); // enabled, speed mode, brake released, system state=1
        MotorProtocol::writeU16LE(f.data,1,quint16(qBound(0,qRound((torque+1000.0)*10.0),65535)));
        MotorProtocol::writeU16LE(f.data,3,quint16(qBound(0,qRound(speed+30000.0),65535)));
        f.data[5]=char(qBound(0,qRound(motorTemp+40.0),255));
        f.data[6]=char(qBound(0,qRound(controllerTemp+40.0),255));
        f.data[7]=char(0); // no fault
        frames.append(f);
    }
    if(simulationTick_%10==0){
        CanFrame f=makeFrame(MotorProtocol::status2BaseId);
        const double voltage=71.7+0.45*qSin(t*0.8);
        const double current=27.6+1.2*qSin(t*1.35+0.4);
        const double phase=5.8+0.25*qSin(t*1.8);
        MotorProtocol::writeU16LE(f.data,0,quint16(qBound(0,qRound(voltage*10.0),65535)));
        MotorProtocol::writeU16LE(f.data,2,quint16(qBound(0,qRound((current+1000.0)*10.0),65535)));
        MotorProtocol::writeU16LE(f.data,4,quint16(qBound(0,qRound(phase*10.0),65535)));
        MotorProtocol::writeU16LE(f.data,6,0); // no limit-power flags
        frames.append(f);
    }
    {
        CanFrame f=makeFrame(MotorProtocol::status3BaseId);
        const qint16 position=qint16(qBound(-32768,qRound(12000.0+8000.0*qSin(t*0.65)),32767));
        MotorProtocol::writeU16LE(f.data,0,quint16(qint32(position)+32768));
        frames.append(f);
    }
    if(!frames.isEmpty())onFrames(frames);
    ++simulationTick_;
}

void MainWindow::toggleConnection()
{
    if(simulationActive_){
        QMessageBox::information(this,"模拟运行中","请先停止模拟，再连接真实 CAN 设备。");
        return;
    }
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
            commandTimer_.stop();
            if (periodicSend_) { QSignalBlocker blocker(periodicSend_); periodicSend_->setChecked(false); }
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
    for(const auto &f:frames){
        addFrameRow(f,false);
        const bool wasStatus1 = state_.hasStatus1;
        if(MotorProtocol::parse(f,nodeId_,state_)){
            if(f.id==MotorProtocol::status1BaseId+quint32(nodeId_)) {
                freshStatus1_=true;
                if (!wasStatus1) {
                    hasRecordedErrorCode_ = true;
                    lastRecordedErrorCode_ = state_.errorCode;
                    if (state_.errorCode != 0) {
                        const quint64 count = ++faultOccurrenceCounts_[state_.errorCode];
                        QSettings settings("JYFFF96", "MotorDebuggingSoftware");
                        settings.beginGroup("FaultOccurrenceCounts");
                        settings.setValue(QString::number(state_.errorCode), QVariant::fromValue<qulonglong>(count));
                        settings.endGroup();
                        settings.sync();
                    }
                } else if (hasRecordedErrorCode_ && state_.errorCode != lastRecordedErrorCode_) {
                    const int oldCode = lastRecordedErrorCode_;
                    const int newCode = state_.errorCode;
                    if (newCode != 0) {
                        const quint64 count = ++faultOccurrenceCounts_[newCode];
                        QSettings settings("JYFFF96", "MotorDebuggingSoftware");
                        settings.beginGroup("FaultOccurrenceCounts");
                        settings.setValue(QString::number(newCode), QVariant::fromValue<qulonglong>(count));
                        settings.endGroup();
                        settings.sync();
                    }
                    if (faultHistoryTable_) {
                        const int row = faultHistoryTable_->rowCount();
                        faultHistoryTable_->insertRow(row);
                        faultHistoryTable_->setItem(row, 0, new QTableWidgetItem(QDateTime::currentDateTime().toString("HH:mm:ss.zzz")));
                        faultHistoryTable_->setItem(row, 1, new QTableWidgetItem(QString("0x%1 → 0x%2").arg(oldCode, 2, 16, QChar('0')).arg(newCode, 2, 16, QChar('0')).toUpper()));
                        faultHistoryTable_->setItem(row, 2, new QTableWidgetItem(newCode == 0 ? "恢复正常" : MotorProtocol::faultName(newCode)));
                        auto *statusItem = new QTableWidgetItem(newCode == 0 ? "已恢复" : "当前故障");
                        statusItem->setForeground(newCode == 0 ? QColor("#55d6a2") : QColor("#ed7777"));
                        faultHistoryTable_->setItem(row, 3, statusItem);
                        while (faultHistoryTable_->rowCount() > 100) faultHistoryTable_->removeRow(0);
                        faultHistoryTable_->scrollToBottom();
                    }
                    appendLog(QString("故障代码变化：0x%1 → 0x%2（%3）")
                        .arg(oldCode, 2, 16, QChar('0')).arg(newCode, 2, 16, QChar('0'))
                        .arg(newCode == 0 ? "恢复正常" : MotorProtocol::faultName(newCode)));
                    lastRecordedErrorCode_ = newCode;
                }
            }
            else if(f.id==MotorProtocol::status2BaseId+quint32(nodeId_))freshStatus2_=true;
            else if(f.id==MotorProtocol::status3BaseId+quint32(nodeId_))freshStatus3_=true;
        }
    }
    updateDashboard();
}
bool MainWindow::frameMatchesFilter(const CanFrame &f,bool transmit) const
{
    const quint32 commandId=MotorProtocol::commandBaseId+quint32(nodeId_);
    const quint32 status1Id=MotorProtocol::status1BaseId+quint32(nodeId_);
    const quint32 status2Id=MotorProtocol::status2BaseId+quint32(nodeId_);
    const quint32 status3Id=MotorProtocol::status3BaseId+quint32(nodeId_);
    switch(currentFrameFilter_){
    case 1:return !transmit&&f.id==status1Id;
    case 2:return !transmit&&f.id==status2Id;
    case 3:return !transmit&&f.id==status3Id;
    case 4:return transmit&&f.id==commandId;
    default:return true;
    }
}
void MainWindow::addFrameRow(const CanFrame &f,bool transmit)
{
    const qint64 timestamp=QDateTime::currentMSecsSinceEpoch();
    recentFrames_.append({f,transmit,timestamp});
    while(recentFrames_.size()>500)recentFrames_.remove(0);
    if(!frameTable_||!frameMatchesFilter(f,transmit))return;
    frameTable_->insertRow(0);
    const QString stamp=QDateTime::fromMSecsSinceEpoch(timestamp).toString("HH:mm:ss.zzz");
    QString bytes;
    for(int i=0;i<f.data.size();++i){if(i)bytes+=' ';bytes+=QString("%1").arg(quint8(f.data[i]),2,16,QChar('0')).toUpper();}
    const QStringList cols={stamp,transmit?"TX":"RX",f.extended?"扩展帧":"标准帧",QString("0x%1").arg(f.id,3,16,QChar('0')).toUpper(),bytes,MotorProtocol::describe(f,nodeId_)};
    for(int col=0;col<cols.size();++col)frameTable_->setItem(0,col,new QTableWidgetItem(cols[col]));
    while(frameTable_->rowCount()>500)frameTable_->removeRow(frameTable_->rowCount()-1);
}
void MainWindow::refreshFrameTable()
{
    if(!frameTable_)return;
    frameTable_->setUpdatesEnabled(false);
    frameTable_->setRowCount(0);
    for(int i=recentFrames_.size()-1;i>=0;--i){
        const auto &record=recentFrames_[i];
        if(!frameMatchesFilter(record.frame,record.transmit))continue;
        const int row=frameTable_->rowCount();
        frameTable_->insertRow(row);
        const CanFrame &f=record.frame;
        const QString stamp=QDateTime::fromMSecsSinceEpoch(record.timestampMs).toString("HH:mm:ss.zzz");
        QString bytes;
        for(int j=0;j<f.data.size();++j){if(j)bytes+=' ';bytes+=QString("%1").arg(quint8(f.data[j]),2,16,QChar('0')).toUpper();}
        const QStringList cols={stamp,record.transmit?"TX":"RX",f.extended?"扩展帧":"标准帧",QString("0x%1").arg(f.id,3,16,QChar('0')).toUpper(),bytes,MotorProtocol::describe(f,nodeId_)};
        for(int col=0;col<cols.size();++col)frameTable_->setItem(row,col,new QTableWidgetItem(cols[col]));
    }
    frameTable_->setUpdatesEnabled(true);
}
void MainWindow::updateDashboard()
{
    if (!gauges_.isEmpty()) {
        gauges_[0]->setValue(state_.speedRpm);
        gauges_[1]->setValue(state_.torqueNm);
        gauges_[2]->setValue(state_.motorTempC);
        gauges_[3]->setValue(state_.controllerTempC);
    }

    if (paramLabels_[0]) paramLabels_[0]->setText(state_.hasStatus2 ? QString::number(state_.busVoltageV, 'f', 1) : "--");
    if (paramLabels_[1]) paramLabels_[1]->setText(state_.hasStatus2 ? QString::number(state_.busCurrentA, 'f', 1) : "--");
    if (paramLabels_[2]) paramLabels_[2]->setText(state_.hasStatus2 ? QString::number(state_.phaseCurrentA, 'f', 1) : "--");
    if (paramLabels_[3]) paramLabels_[3]->setText(state_.hasStatus3 ? QString::number(state_.position) : "--");

    auto setText = [this](const char *name, const QString &text) {
        if (auto *label = findChild<QLabel*>(QString::fromLatin1(name)))
            label->setText(text);
    };
    const QString system = !state_.hasStatus1 ? "等待数据" :
        state_.systemState == 0 ? "自检" : state_.systemState == 1 ? "待机" :
        state_.systemState == 2 ? "故障" : "保留";
    setText("pillSystem", QString("●  MCU 系统状态：%1").arg(system));
    setText("pillEnable", QString("●  使能状态：%1").arg(state_.hasStatus1 ? (state_.enabled ? "使能" : "未使能") : "未知"));
    setText("pillMode", QString("●  驱动模式（上报）：%1").arg(state_.hasStatus1 ? (state_.driveModeSpeed ? "速度" : "扭矩") : "未知"));
    setText("pillBrake", QString("●  电磁刹：%1").arg(state_.hasStatus1 ? (state_.brakeReleased ? "松闸" : "抱闸") : "未知"));
    setText("pillFault", QString("●  故障：%1").arg(state_.hasStatus1 && state_.errorCode ? MotorProtocol::faultName(state_.errorCode) : (state_.hasStatus1 ? "无" : "未知")));
    int activeLimits = 0;
    for (int i = 0; i < 13; ++i) if (state_.limitFlags & (1u << i)) ++activeLimits;
    setText("pillLimit", QString("●  限功率：%1").arg(state_.hasStatus2 ? (activeLimits ? QString::number(activeLimits) + " 项" : "无") : "未知"));

    setText("statusBitValue0", state_.hasStatus1 ? (state_.enabled ? "1" : "0") : "--");
    setText("statusBitValue1", state_.hasStatus1 ? (state_.driveModeSpeed ? "1" : "0") : "--");
    setText("statusBitValue2", state_.hasStatus1 ? (state_.brakeReleased ? "1" : "0") : "--");
    setText("statusBitValue3", state_.hasStatus1 ? QString::number(state_.systemState) : "--");
    setText("statusBitValue4", "0");
    setText("detailMotorTemp", state_.hasStatus1 ? QString("%1 °C   Byte5 · 偏移 -40").arg(state_.motorTempC, 0, 'f', 1) : "--");
    setText("detailControllerTemp", state_.hasStatus1 ? QString("%1 °C   Byte6 · 偏移 -40").arg(state_.controllerTempC, 0, 'f', 1) : "--");
    setText("detailErrorCode", state_.hasStatus1 ? QString("0x%1 · %2   Byte7").arg(state_.errorCode, 2, 16, QChar('0')).arg(MotorProtocol::faultName(state_.errorCode)) : "--");

    if (statusSummary_)
        statusSummary_->setText(QString("● MCU：%1 · 使能：%2 · 模式：%3")
            .arg(system).arg(state_.enabled ? "已使能" : "未使能")
            .arg(state_.driveModeSpeed ? "速度" : "扭矩"));
    if (faultSummary_)
        faultSummary_->setText(QString("故障：%1（%2）").arg(state_.errorCode).arg(MotorProtocol::faultName(state_.errorCode)));
    if (faultCodeValueLabel_)
        faultCodeValueLabel_->setText(state_.hasStatus1
            ? QString("0x%1 · %2").arg(state_.errorCode, 2, 16, QChar('0')).toUpper().arg(MotorProtocol::faultName(state_.errorCode))
            : "--");
    if (systemStateValueLabel_)
        systemStateValueLabel_->setText(!state_.hasStatus1 ? "--" :
            state_.systemState == 0 ? "自检" : state_.systemState == 1 ? "待机" :
            state_.systemState == 2 ? "故障" : "保留");
    // Reuse activeLimits calculated above for the status-bar limit summary.
    if (limitCountValueLabel_)
        limitCountValueLabel_->setText(state_.hasStatus2 ? QString("%1 项").arg(activeLimits) : "--");
    if (faultHistoryCountLabel_)
        faultHistoryCountLabel_->setText(faultHistoryTable_ ? QString("%1 条").arg(faultHistoryTable_->rowCount()) : "0 条");

    const int codes[] = {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,20,21,22,23,27,29,35,37,40,41};
    for (int i = 0; i < faultCodeCards_.size() && i < int(sizeof(codes)/sizeof(codes[0])); ++i) {
        auto *label = faultCodeCards_[i];
        if (!label) continue;
        const int code = codes[i];
        const bool active = state_.hasStatus1 && state_.errorCode == code && code != 0;
        const bool normal = state_.hasStatus1 && state_.errorCode == 0 && code == 0;
        label->setText(QString("0x%1   %2%3").arg(code, 2, 16, QChar('0')).toUpper()
            .arg(MotorProtocol::faultName(code)).arg(active ? "   · 当前故障" : normal ? "   · 正常" : ""));
        if (i < faultCodeCountLabels_.size() && faultCodeCountLabels_[i])
            faultCodeCountLabels_[i]->setText(QString("%1 次").arg(faultOccurrenceCounts_.value(code, 0)));
        if (auto *card = qobject_cast<QFrame*>(label->parentWidget())) {
            card->setStyleSheet(active
                ? "QFrame#faultCodeCard{background:#321c24;border:1px solid #a94d5b;border-radius:6px;}"
                : normal
                    ? "QFrame#faultCodeCard{background:#142a29;border:1px solid #28604f;border-radius:6px;}"
                    : "QFrame#faultCodeCard{background:#101827;border:1px solid #223148;border-radius:6px;}");
        }
        label->setStyleSheet(active ? "color:#ff9a9a;font-size:8pt;font-weight:700;background:transparent;border:0;"
            : normal ? "color:#6bd6ad;font-size:8pt;font-weight:700;background:transparent;border:0;"
                     : "color:#8fa6c5;font-size:8pt;background:transparent;border:0;");
    }
    const QString limitNames[] = {
        "电机过温限功率", "控制器过温限功率", "过压限功率", "欠压限功率",
        "相电流限功率", "母线电流限功率", "超速限速", "过载限幅",
        "功率超限限功率", "控制器温度传感器损坏限功率",
        "电机温度传感器损坏限功率", "母线电流传感器故障", "通讯故障"
    };
    for (int i = 0; i < limitBitCards_.size() && i < 13; ++i) {
        const bool triggered = state_.hasStatus2 && (state_.limitFlags & (1u << i));
        auto *label = limitBitCards_[i];
        if (!label) continue;
        label->setText(QString("Bit%1   %2   ·   %3").arg(48 + i).arg(limitNames[i])
            .arg(!state_.hasStatus2 ? "--" : triggered ? "触发" : "正常"));
        if (auto *card = qobject_cast<QFrame*>(label->parentWidget()))
            card->setStyleSheet(triggered
                ? "QFrame#limitBitCard{background:#30271a;border:1px solid #80652f;border-radius:6px;}"
                : "QFrame#limitBitCard{background:#101827;border:1px solid #223148;border-radius:6px;}");
        label->setStyleSheet(triggered
            ? "color:#f3c76b;font-size:8pt;font-weight:700;background:transparent;border:0;"
            : "color:#8fa6c5;font-size:8pt;background:transparent;border:0;");
    }
}
void MainWindow::syncCommandDataFromParameters()
{
    if(syncingCommandFields_||!rawData_||!rawId_)return;
    const QString id=rawId_->text().trimmed();
    if(id.compare("201",Qt::CaseInsensitive)!=0&&id.compare("0x201",Qt::CaseInsensitive)!=0){if(commandPreview_)commandPreview_->setText("当前 ID 非 0x201，参数变化不会覆盖原始 DATA");return;}
    MotorCommand command;command.enable=enableCommand_->isChecked();command.driveMode=quint8(driveMode_->currentIndex());command.locate=locateCommand_->isChecked();
    command.torqueNm=torque_->value();command.speedRpm=qint16(speed_->value());command.position=qint16(position_->value());
    const CanFrame frame=MotorProtocol::buildCommand(command,nodeId_);QStringList bytes;
    for(int i=0;i<frame.data.size();++i)bytes<<QString("%1").arg(quint8(frame.data[i]),2,16,QChar('0')).toUpper();
    syncingCommandFields_=true;rawData_->setText(bytes.join(' '));syncingCommandFields_=false;
    if(torqueCurrent_)torqueCurrent_->setText(QString("%1 N·m").arg(torque_->value(),0,'f',1));
    if(speedCurrent_)speedCurrent_->setText(QString("%1 rpm").arg(speed_->value()));
    if(positionCurrent_)positionCurrent_->setText(QString("%1 cnt").arg(position_->value()));
    refreshCommandDecodeTable();if(commandPreview_)commandPreview_->setText("参数修改已换算为 DATA（Intel 小端）");
}
bool MainWindow::syncCommandParametersFromData(QString *error)
{
    if(syncingCommandFields_)return true;
    const QString id=rawId_?rawId_->text().trimmed():QString();
    if(id.compare("201",Qt::CaseInsensitive)!=0&&id.compare("0x201",Qt::CaseInsensitive)!=0){if(error)*error="当前帧 ID 不是 0x201";return false;}
    const QStringList parts=rawData_->text().split(QRegularExpression("[\\s,;]+"),Qt::SkipEmptyParts);
    if(parts.size()!=8){if(error)*error="VCU1_Command 必须恰好包含 8 个十六进制字节";return false;}
    QByteArray data;
    for(const QString &part:parts){bool ok=false;const int value=part.toInt(&ok,16);if(!ok||value<0||value>255||part.size()>2){if(error)*error=QString("无效的十六进制字节：%1").arg(part);return false;}data.append(char(value));}
    const quint8 flags=quint8(data[0]);const int mode=(flags>>1)&0x03;
    if(mode>2){if(error)*error="Byte0 的驱动模式值为 3，协议未定义，参数未更新";return false;}
    const double torque=MotorProtocol::readU16LE(data,1)*0.1-1000.0;
    const int speed=int(MotorProtocol::readU16LE(data,3))-30000;
    const int position=int(MotorProtocol::readU16LE(data,5))-32768;
    syncingCommandFields_=true;
    {
        const QSignalBlocker b0(enableCommand_),b1(locateCommand_),b2(driveMode_);
        const QSignalBlocker b3(torque_),b4(speed_),b5(position_);
        const QSignalBlocker b6(torqueSlider_),b7(speedSlider_),b8(positionSlider_);
        enableCommand_->setChecked(flags&0x01);driveMode_->setCurrentIndex(mode);locateCommand_->setChecked(flags&0x08);
        torque_->setValue(torque);speed_->setValue(speed);position_->setValue(position);
        torqueSlider_->setValue(MotorProtocol::readU16LE(data,1));speedSlider_->setValue(MotorProtocol::readU16LE(data,3));positionSlider_->setValue(MotorProtocol::readU16LE(data,5));
        if(driveModeButtons_&&driveModeButtons_->button(mode))driveModeButtons_->button(mode)->setChecked(true);
    }
    syncingCommandFields_=false;
    if(torqueCurrent_)torqueCurrent_->setText(QString("%1 N·m").arg(torque,0,'f',1));
    if(speedCurrent_)speedCurrent_->setText(QString("%1 rpm").arg(speed));
    if(positionCurrent_)positionCurrent_->setText(QString("%1 cnt").arg(position));
    refreshCommandDecodeTable();
    if(commandPreview_)commandPreview_->setText(QString("DATA 已反向解析：转矩 %1 N·m · 转速 %2 rpm · 位置 %3 cnt").arg(torque,0,'f',1).arg(speed).arg(position));
    return true;
}
void MainWindow::refreshCommandDecodeTable()
{
    if(!commandDecodeTable_||!rawData_)return;
    const QStringList parts=rawData_->text().split(QRegularExpression("[\\s,;]+"),Qt::SkipEmptyParts);if(parts.size()!=8)return;
    QByteArray d;for(const QString &part:parts){bool ok=false;int n=part.toInt(&ok,16);if(!ok||n<0||n>255||part.size()>2)return;d.append(char(n));}
    const quint8 flags=quint8(d[0]);const quint16 tr=MotorProtocol::readU16LE(d,1),sp=MotorProtocol::readU16LE(d,3),ps=MotorProtocol::readU16LE(d,5);
    const QString rows[5][4]={
        {"Byte0","控制位",QString("0x%1").arg(flags,2,16,QChar('0')).toUpper(),QString("使能=%1 · 模式=%2 · 定位=%3 · 预留=%4").arg(flags&1).arg((flags>>1)&3).arg((flags>>3)&1).arg((flags>>4)&15)},
        {"Byte1-2","TorqueCmd",QString("0x%1").arg(tr,4,16,QChar('0')).toUpper(),QString("%1 N·m（原始值 %2）").arg(tr*0.1-1000.0,0,'f',1).arg(tr)},
        {"Byte3-4","SpeedCmd",QString("0x%1").arg(sp,4,16,QChar('0')).toUpper(),QString("%1 rpm（原始值 %2）").arg(int(sp)-30000).arg(sp)},
        {"Byte5-6","PosCmd",QString("0x%1").arg(ps,4,16,QChar('0')).toUpper(),QString("%1 cnt（原始值 %2）").arg(int(ps)-32768).arg(ps)},
        {"Byte7","预留",QString("0x%1").arg(quint8(d[7]),2,16,QChar('0')).toUpper(),"置 00H"}
    };
    for(int row=0;row<5;++row)for(int col=0;col<4;++col){auto *item=commandDecodeTable_->item(row,col);if(!item){item=new QTableWidgetItem;commandDecodeTable_->setItem(row,col,item);}item->setText(rows[row][col]);}
    for(int bit=0;bit<8;++bit)if(commandBitLabels_[bit])commandBitLabels_[bit]->setText(QString::number((flags>>bit)&1));
}
void MainWindow::sendCommand(){sendCurrentCommand(true);}
bool MainWindow::sendCurrentCommand(bool confirm)
{
    if(!adapter_.isConnected()){if(confirm)QMessageBox::warning(this,"发送失败","请先连接 CAN 设备。");return false;}
    QString error;if(!syncCommandParametersFromData(&error)){if(confirm)QMessageBox::warning(this,"DATA 格式错误",error);return false;}
    bool ok=false;const quint32 id=rawId_->text().trimmed().toUInt(&ok,16);
    if(!ok||id>0x7ff){if(confirm)QMessageBox::warning(this,"帧 ID 错误","请输入 0x000～0x7FF 范围内的标准 CAN ID。");return false;}
    const QStringList parts=rawData_->text().split(QRegularExpression("[\\s,;]+"),Qt::SkipEmptyParts);CanFrame frame;frame.id=id;
    for(const QString &part:parts){bool parsed=false;const int value=part.toInt(&parsed,16);if(!parsed||value<0||value>255||part.size()>2)return false;frame.data.append(char(value));}
    if(confirm){const QString prompt=QString("即将发送电机控制指令：\nID: 0x%1\nDATA: %2\n使能：%3\n模式：%4\n转矩：%5 N·m\n转速：%6 rpm\n位置：%7 cnt\n\n请确认电机已固定、急停可用且周边安全。是否继续？").arg(frame.id,3,16,QChar('0')).arg(rawData_->text()).arg(enableCommand_->isChecked()?"是":"否").arg(driveMode_->currentText()).arg(torque_->value(),0,'f',1).arg(speed_->value()).arg(position_->value());
        if(QMessageBox::warning(this,"高风险操作确认",prompt,QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return false;}
    QString err;if(!adapter_.sendFrame(frame,&err)){if(confirm)QMessageBox::warning(this,"发送失败",err);return false;}
    addFrameRow(frame,true);++totalCommandSent_;if(sentCountLabel_)sentCountLabel_->setText(QString("已发送 %1 次").arg(totalCommandSent_));appendLog("已发送 VCU1_Command: "+rawData_->text());return true;
}
void MainWindow::togglePeriodicSend(bool enabled)
{
    if(!enabled){commandTimer_.stop();appendLog("已停止周期发送");return;}
    if(!adapter_.isConnected()){QSignalBlocker blocker(periodicSend_);periodicSend_->setChecked(false);QMessageBox::warning(this,"无法启动周期发送","请先连接 CAN 设备。");return;}
    QString error;if(!syncCommandParametersFromData(&error)){QSignalBlocker blocker(periodicSend_);periodicSend_->setChecked(false);QMessageBox::warning(this,"DATA 格式错误",error);return;}
    const QString prompt=QString("即将开始周期发送 VCU1_Command：\n周期：%1 ms\n次数：%2（0 表示不限）\nDATA：%3\n\n电机控制指令可能导致电机运动，请确认机械固定、急停可用且周边安全。是否继续？").arg(sendPeriod_->value()).arg(sendCount_->value()).arg(rawData_->text());
    if(QMessageBox::warning(this,"周期发送安全确认",prompt,QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes){QSignalBlocker blocker(periodicSend_);periodicSend_->setChecked(false);return;}
    periodicSent_=0;commandTimer_.start(sendPeriod_->value());appendLog(QString("开始周期发送，周期 %1 ms，次数 %2").arg(sendPeriod_->value()).arg(sendCount_->value()));
}
void MainWindow::sendPeriodicCommand()
{
    if(!periodicSend_||!periodicSend_->isChecked()){commandTimer_.stop();return;}
    if(!sendCurrentCommand(false)){commandTimer_.stop();QSignalBlocker blocker(periodicSend_);periodicSend_->setChecked(false);appendLog("周期发送中断：发送失败");return;}
    ++periodicSent_;if(sendCount_->value()>0&&periodicSent_>=sendCount_->value()){commandTimer_.stop();QSignalBlocker blocker(periodicSend_);periodicSend_->setChecked(false);appendLog("周期发送完成");}
}
void MainWindow::sendRawFrame()
{
    if(!adapter_.isConnected()){QMessageBox::warning(this,"发送失败","请先连接 CAN 设备。");return;}
    bool ok=false;quint32 id=rawId_->text().toUInt(&ok,16);if(!ok||id>0x7ff){QMessageBox::warning(this,"格式错误","标准 CAN ID 应为 0x000～0x7FF。");return;}
    const QStringList parts=rawData_->text().split(QRegularExpression("[\\s,;]+"),Qt::SkipEmptyParts);if(parts.size()>8){QMessageBox::warning(this,"格式错误","最多允许 8 个字节。");return;}
    CanFrame f;f.id=id;for(const auto &part:parts){bool b=false;int n=part.toInt(&b,16);if(!b||n<0||n>255||part.size()>2){QMessageBox::warning(this,"格式错误","DATA 必须是十六进制字节。");return;}f.data.append(char(n));}
    if(id==MotorProtocol::commandBaseId+quint32(nodeId_)){
        if(f.data.size()!=8){QMessageBox::warning(this,"格式错误","VCU1_Command 必须恰好为 8 字节。");return;}
        QString syncError;
        if(!syncCommandParametersFromData(&syncError)){QMessageBox::warning(this,"参数解析失败",syncError);return;}
    }
    if(QMessageBox::warning(this,"原始 CAN 发送确认",QString("将向 ID 0x%1 发送 %2 字节数据。该操作可能影响电机控制器，确认继续？").arg(id,3,16,QChar('0')).arg(f.data.size()),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    QString err;if(!adapter_.sendFrame(f,&err)){QMessageBox::warning(this,"发送失败",err);return;}addFrameRow(f,true);appendLog("原始帧发送成功");
}
void MainWindow::appendLog(const QString &s){if(logView_)logView_->appendPlainText(QDateTime::currentDateTime().toString("HH:mm:ss.zzz")+"  "+s);}
void MainWindow::updateWave()
{
    if(!wave_)return;
    const qint64 now=QDateTime::currentMSecsSinceEpoch();
    // Only record values from newly received CAN status frames, not stale
    // values after a device has disconnected.
    if(freshStatus1_){
        wave_->appendSample(0,state_.speedRpm,now);
        wave_->appendSample(1,state_.torqueNm,now);
        wave_->appendSample(6,state_.motorTempC,now);
        wave_->appendSample(7,state_.controllerTempC,now);
    }
    if(freshStatus2_){
        wave_->appendSample(2,state_.busVoltageV,now);
        wave_->appendSample(3,state_.busCurrentA,now);
        wave_->appendSample(4,state_.phaseCurrentA,now);
    }
    if(freshStatus3_)wave_->appendSample(5,state_.position,now);
    freshStatus1_=freshStatus2_=freshStatus3_=false;
    wave_->refreshDisplay();
    updateWaveReadout();
}
void MainWindow::updateWaveReadout()
{
    if(!wave_)return;
    const int metric=wave_->metric();
    const QString name=WaveformWidget::metricName(metric);
    const QString unit=WaveformWidget::metricUnit(metric);
    const WaveStats s=wave_->stats(metric,QDateTime::currentMSecsSinceEpoch());
    if(waveHeading_)waveHeading_->setText("实时波形 · "+name);
    if(waveCurrent_)waveCurrent_->setText(s.valid ?
        QString("当前 %1 %2").arg(s.current,0,'f',2).arg(unit) : "当前 --");
    const QString captions[]={"当前","平均","最小","最大"};
    const double values[]={s.current,s.average,s.minimum,s.maximum};
    for(int i=0;i<4;++i){
        if(waveStats_[i])waveStats_[i]->setText(s.valid ?
            QString("%1  %2 %3").arg(captions[i]).arg(values[i],0,'f',2).arg(unit) :
            captions[i]+"  --");
    }
    if(waveSource_)waveSource_->setText(
        QString("数据来源：%1   ·   转速、转矩、温度来自 Status1（20 ms）；电压、电流来自 Status2（100 ms）；位置来自 Status3（10 ms）。")
        .arg(WaveformWidget::metricSource(metric)));
}

void MainWindow::showPage(int i){pages_->setCurrentIndex(i);}
