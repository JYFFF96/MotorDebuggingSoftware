#pragma once
#include <QWidget>
#include <QVector>
#include <QPair>
#include <QColor>
#include <QtGlobal>
#include <array>

class GaugeWidget:public QWidget{
    Q_OBJECT
public:
    explicit GaugeWidget(const QString &title,const QString &unit,double min,double max,QWidget *parent=nullptr);
    void setValue(double value);
    void setRange(double min,double max);
    void setDirectional(bool directional);
protected:
    void paintEvent(QPaintEvent *event) override;
private:
    QString title_,unit_;
    double min_=0,max_=100,value_=0;
    bool directional_=false;
};

struct WaveStats {
    bool valid=false;
    double current=0, average=0, minimum=0, maximum=0;
    int count=0;
};

// Independent 12-second histories for all eight protocol measurements.
class WaveformWidget:public QWidget{
    Q_OBJECT
public:
    explicit WaveformWidget(QWidget *parent=nullptr);
    void setMetric(int metric);
    int metric() const { return selectedMetric_; }
    void appendSample(int metric,double value,qint64 timestampMs);
    void clearMetric(int metric);
    WaveStats stats(int metric,qint64 nowMs) const;
    void refreshDisplay();
    static QString metricName(int metric);
    static QString metricUnit(int metric);
    static QString metricSource(int metric);
    static QColor metricColor(int metric);
    static constexpr int metricCount=8;
    static constexpr qint64 windowMs=12000;
protected:
    void paintEvent(QPaintEvent *event) override;
private:
    using Point=QPair<qint64,double>;
    std::array<QVector<Point>,metricCount> histories_;
    int selectedMetric_=0;
};
