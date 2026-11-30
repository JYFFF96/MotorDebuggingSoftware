#pragma once
#include <QWidget>
#include <QVector>
#include <QPair>

class GaugeWidget:public QWidget{
    Q_OBJECT
public:
    explicit GaugeWidget(const QString &title,const QString &unit,double min,double max,QWidget *parent=nullptr);
    void setValue(double value);
    void setRange(double min,double max);
protected:
    void paintEvent(QPaintEvent *event) override;
private:
    QString title_,unit_;
    double min_=0,max_=100,value_=0;
};

class WaveformWidget:public QWidget{
    Q_OBJECT
public:
    explicit WaveformWidget(QWidget *parent=nullptr);
    void setSeriesName(const QString &name,const QString &unit);
    void appendValue(double value);
    void clear();
protected:
    void paintEvent(QPaintEvent *event) override;
private:
    QString name_="实时转速",unit_="rpm";
    QVector<double> values_;
};
