#pragma once
#include "canadapter.h"
#include "widgets.h"
#include <QMainWindow>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QStackedWidget>
#include <QLabel>
#include <QTableWidget>
#include <QComboBox>
#include <QSpinBox>
#include <QLineEdit>
#include <QCheckBox>
#include <QTimer>
#include <QVector>

class MainWindow:public QMainWindow{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent=nullptr);
    ~MainWindow() override;
private slots:
    void toggleConnection();
    void onFrames(const QVector<CanFrame>&frames);
    void sendCommand();
    void sendRawFrame();
    void updateWave();
    void showPage(int index);
private:
    QWidget *buildDashboard();
    QWidget *buildWavePage();
    QWidget *buildCanPage();
    QWidget *buildFaultPage();
    QWidget *buildProtocolPage();
    void applyStyle();
    void updateDashboard();
    void addFrameRow(const CanFrame &frame, bool transmit=false);
    void appendLog(const QString &text);

    CanAdapter adapter_;
    MotorState state_;
    int nodeId_=1;
    QStackedWidget *pages_=nullptr;
    QLabel *connectionLabel_=nullptr,*sideConnectionInfo_=nullptr,*sideConnectionState_=nullptr;
    QPushButton *connectButton_=nullptr;
    QComboBox *deviceIndex_=nullptr,*channel_=nullptr,*baud_=nullptr;
    QVector<GaugeWidget*> gauges_;
    QLabel *paramLabels_[4]{};
    QLabel *statusSummary_=nullptr,*faultSummary_=nullptr;
    WaveformWidget *wave_=nullptr;
    QComboBox *waveMetric_=nullptr;
    QTableWidget *frameTable_=nullptr;
    QTableWidget *faultTable_=nullptr,*limitTable_=nullptr;
    QPlainTextEdit *logView_=nullptr;
    QLineEdit *rawId_=nullptr,*rawData_=nullptr;
    QSpinBox *torque_=nullptr,*speed_=nullptr,*position_=nullptr;
    QComboBox *driveMode_=nullptr;
    QCheckBox *enableCommand_=nullptr,*locateCommand_=nullptr;
    QLabel *commandPreview_=nullptr;
    QTimer waveTimer_;
    QVector<CanFrame> recentFrames_;
};
