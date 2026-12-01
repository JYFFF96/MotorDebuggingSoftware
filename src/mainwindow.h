#pragma once

// Set to 0 to hide the temporary protocol data simulator button.
#ifndef ENABLE_SIMULATION_BUTTON
#define ENABLE_SIMULATION_BUTTON 1
#endif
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
#include <QDoubleSpinBox>
#include <QSignalBlocker>
#include <QLineEdit>
#include <QCheckBox>
#include <QSlider>
#include <QButtonGroup>
#include <QTimer>
#include <QVector>
#include <QMap>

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
    void togglePeriodicSend(bool enabled);
    void sendPeriodicCommand();
    void updateWave();
    void updateWaveReadout();
    void toggleSimulation();
    void generateSimulationFrames();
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
    void refreshFrameTable();
    bool frameMatchesFilter(const CanFrame &frame, bool transmit) const;
    void syncCommandDataFromParameters();
    bool syncCommandParametersFromData(QString *error=nullptr);
    void refreshCommandDecodeTable();
    bool sendCurrentCommand(bool confirm);
    void appendLog(const QString &text);

    CanAdapter adapter_;
    MotorState state_;
    int nodeId_=1;
    int currentDeviceIndex_=0,currentChannel_=0,currentBaudKbps_=250;
    QStackedWidget *pages_=nullptr;
    QLabel *sideConnectionState_=nullptr;
    QVector<GaugeWidget*> gauges_;
    QLabel *paramLabels_[4]{};
    QLabel *statusSummary_=nullptr,*faultSummary_=nullptr;
    WaveformWidget *wave_=nullptr;
    QLabel *waveHeading_=nullptr,*waveCurrent_=nullptr,*waveSource_=nullptr;
    QLabel *waveStats_[4]{};
    QVector<QPushButton*> waveTabs_;
    bool freshStatus1_=false,freshStatus2_=false,freshStatus3_=false;
    QTableWidget *frameTable_=nullptr;
    int currentFrameFilter_=0;
    QTableWidget *faultTable_=nullptr,*limitTable_=nullptr,*faultHistoryTable_=nullptr;
    QLabel *faultCodeValueLabel_=nullptr,*systemStateValueLabel_=nullptr;
    QLabel *limitCountValueLabel_=nullptr,*faultHistoryCountLabel_=nullptr;
    QVector<QLabel*> faultCodeCards_,faultCodeCountLabels_,limitBitCards_;
    QMap<int, quint64> faultOccurrenceCounts_;
    bool hasRecordedErrorCode_=false;
    int lastRecordedErrorCode_=0;
    QPlainTextEdit *logView_=nullptr;
    QLineEdit *rawId_=nullptr,*rawData_=nullptr;
    QDoubleSpinBox *torque_=nullptr;
    QSpinBox *speed_=nullptr,*position_=nullptr;
    bool syncingCommandFields_=false;
    QComboBox *driveMode_=nullptr;
    QCheckBox *enableCommand_=nullptr,*locateCommand_=nullptr,*periodicSend_=nullptr;
    QSpinBox *sendPeriod_=nullptr,*sendCount_=nullptr;
    QSlider *torqueSlider_=nullptr,*speedSlider_=nullptr,*positionSlider_=nullptr;
    QLabel *commandBitLabels_[8]{};
    QTableWidget *commandDecodeTable_=nullptr;
    QLabel *torqueCurrent_=nullptr,*speedCurrent_=nullptr,*positionCurrent_=nullptr,*sentCountLabel_=nullptr;
    QButtonGroup *driveModeButtons_=nullptr;
    QTimer commandTimer_;
    int periodicSent_=0;
    quint64 totalCommandSent_=0;
    QLabel *commandPreview_=nullptr;
    QTimer waveTimer_;
    QTimer simulationTimer_;
    QPushButton *simulationButton_=nullptr;
    qint64 simulationStartMs_=0;
    int simulationTick_=0;
    bool simulationActive_=false;
    struct FrameMonitorRecord { CanFrame frame; bool transmit=false; qint64 timestampMs=0; };
    QVector<FrameMonitorRecord> recentFrames_;
};
