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
    QTableWidget *faultTable_=nullptr,*limitTable_=nullptr;
    QPlainTextEdit *logView_=nullptr;
    QLineEdit *rawId_=nullptr,*rawData_=nullptr;
    QDoubleSpinBox *torque_=nullptr;
    QSpinBox *speed_=nullptr,*position_=nullptr;
    bool syncingCommandFields_=false;
    QComboBox *driveMode_=nullptr;
    QCheckBox *enableCommand_=nullptr,*locateCommand_=nullptr;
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
