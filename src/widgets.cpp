#include "widgets.h"
#include <QPainter>
#include <QPainterPath>
#include <QDateTime>
#include <QLinearGradient>
#include <QStringList>
#include <QSizePolicy>
#include <QtMath>
#include <algorithm>

GaugeWidget::GaugeWidget(const QString&t,const QString&u,double lo,double hi,QWidget*p):QWidget(p),title_(t),unit_(u),min_(lo),max_(hi){setMinimumSize(170,190);}
void GaugeWidget::setValue(double v){value_=v;update();}
void GaugeWidget::setRange(double lo,double hi){min_=lo;max_=hi;update();}
void GaugeWidget::setDirectional(bool directional){directional_=directional;update();}
void GaugeWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(),QColor("#101827"));
    const QPointF c(width()/2.0,height()*0.51);const double r=qMin(width()*0.39,height()*0.34);
    p.setPen(QPen(QColor("#26364c"),10,Qt::SolidLine,Qt::RoundCap));p.drawArc(QRectF(c.x()-r,c.y()-r,r*2,r*2),225*16,-270*16);
    // Speed and torque use unsigned dial magnitudes; direction is shown in the caption.
    const double displayValue=directional_?qAbs(value_):value_;
    const double ratio=qBound(0.0,(displayValue-min_)/(max_-min_),1.0);
    p.setPen(QPen(QColor("#58cbe8"),10,Qt::SolidLine,Qt::RoundCap));p.drawArc(QRectF(c.x()-r,c.y()-r,r*2,r*2),225*16,int(-270*16*ratio));
    for(int i=0;i<=6;++i){double a=qDegreesToRadians(225.0-i*45.0);QPointF a1(c.x()+qCos(a)*(r-5),c.y()-qSin(a)*(r-5));QPointF a2(c.x()+qCos(a)*(r-17),c.y()-qSin(a)*(r-17));p.setPen(QPen(QColor("#50627d"),2));p.drawLine(a1,a2);}
    const double angle=qDegreesToRadians(225.0-270.0*ratio);p.setPen(QPen(QColor("#e6eefb"),2.5));p.drawLine(c,QPointF(c.x()+qCos(angle)*(r-24),c.y()-qSin(angle)*(r-24)));p.setBrush(QColor("#dce8f8"));p.setPen(Qt::NoPen);p.drawEllipse(c,4,4);
    p.setPen(QColor("#f1f6ff"));QFont f=p.font();f.setBold(true);f.setPointSize(18);p.setFont(f);p.drawText(QRect(0,int(c.y()+18),width(),30),Qt::AlignCenter,QString::number(displayValue,'f',directional_ && unit_ == "rpm" ? 0 : 1));
    f.setPointSize(9);f.setBold(false);p.setFont(f);p.setPen(QColor("#8ca2c1"));const QString direction = directional_ && value_ != 0.0 ? (value_ < 0.0 ? "后退" : "前进") : QString();
    const QString caption = title_ + (direction.isEmpty() ? QString() : QString(" · ") + direction);
    p.drawText(QRect(0,height()-30,width(),20),Qt::AlignCenter,caption+"  "+unit_);
    p.drawText(QRect(8,int(c.y()+r-10),60,18),Qt::AlignLeft,QString::number(min_,'f',0));p.drawText(QRect(width()-68,int(c.y()+r-10),60,18),Qt::AlignRight,QString::number(max_,'f',0));
}
WaveformWidget::WaveformWidget(QWidget *parent):QWidget(parent)
{
    setMinimumHeight(310);
    setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
}
QString WaveformWidget::metricName(int index)
{
    static const QStringList names={"实际转速","实际转矩","母线电压","母线电流","相电流","当前位置","电机温度","控制器温度"};
    return index>=0&&index<metricCount?names[index]:QString();
}
QString WaveformWidget::metricUnit(int index)
{
    static const QStringList units={"rpm","N·m","V","A","A","cnt","°C","°C"};
    return index>=0&&index<metricCount?units[index]:QString();
}
QString WaveformWidget::metricSource(int index)
{
    static const QStringList sources={
        "Status1 Byte3–4","Status1 Byte1–2","Status2 Byte0–1","Status2 Byte2–3",
        "Status2 Byte4–5","Status3 Byte0–1","Status1 Byte5","Status1 Byte6"
    };
    return index>=0&&index<metricCount?sources[index]:QString();
}
QColor WaveformWidget::metricColor(int index)
{
    static const char *colors[]={"#5bcce9","#a68cf5","#f3c33d","#5ed8a4","#63cabb","#d977b6","#ef9a4b","#ed7774"};
    return QColor(colors[qBound(0,index,metricCount-1)]);
}
void WaveformWidget::setMetric(int metric)
{
    if(metric<0||metric>=metricCount)return;
    selectedMetric_=metric;
    update(); // never clear the other seven channels when switching
}
void WaveformWidget::appendSample(int metric,double value,qint64 timestampMs)
{
    if(metric<0||metric>=metricCount||!qIsFinite(value))return;
    auto &history=histories_[metric];
    if(!history.isEmpty()&&timestampMs<=history.last().first){
        if(timestampMs==history.last().first)history.last().second=value;
        return;
    }
    history.append(qMakePair(timestampMs,value));
    const qint64 cutoff=timestampMs-windowMs;
    int old=0;
    while(old<history.size()&&history[old].first<cutoff)++old;
    if(old)history.remove(0,old);
    if(metric==selectedMetric_)update();
}
void WaveformWidget::clearMetric(int metric)
{
    if(metric<0||metric>=metricCount)return;
    histories_[metric].clear();
    update();
}
WaveStats WaveformWidget::stats(int metric,qint64 nowMs) const
{
    WaveStats result;
    if(metric<0||metric>=metricCount)return result;
    double sum=0;
    const qint64 cutoff=nowMs-windowMs;
    for(const auto &point:histories_[metric]){
        if(point.first<cutoff||point.first>nowMs)continue;
        const double v=point.second;
        if(!result.valid){result.minimum=v;result.maximum=v;}
        result.minimum=qMin(result.minimum,v);
        result.maximum=qMax(result.maximum,v);
        result.current=v;
        sum+=v;
        result.count++;
        result.valid=true;
    }
    if(result.valid)result.average=sum/double(result.count);
    return result;
}
void WaveformWidget::refreshDisplay(){update();}
void WaveformWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(),QColor("#0b121e"));
    const QRectF plot=QRectF(62,22,qMax(60,width()-80),qMax(90,height()-62));
    const QColor tint=metricColor(selectedMetric_);
    const qint64 now=QDateTime::currentMSecsSinceEpoch();
    const auto &history=histories_[selectedMetric_];
    const WaveStats st=stats(selectedMetric_,now);
    double lo=0,hi=1;
    if(st.valid){
        const double delta=st.maximum-st.minimum;
        const double pad=qMax(0.05,delta*0.18);
        lo=st.minimum-pad;
        hi=st.maximum+pad;
    }
    QFont f=p.font();f.setPointSize(8);p.setFont(f);
    for(int i=0;i<=5;++i){
        const double y=plot.top()+i*plot.height()/5.0;
        p.setPen(QPen(QColor("#1c293a"),1));
        p.drawLine(QPointF(plot.left(),y),QPointF(plot.right(),y));
        p.setPen(QColor("#576b86"));
        const double number=hi-(hi-lo)*i/5.0;
        p.drawText(QRectF(0,y-9,54,18),Qt::AlignRight|Qt::AlignVCenter,QString::number(number,'f',qAbs(hi-lo)<1?2:1));
    }
    for(int i=0;i<=6;++i){
        const double x=plot.left()+i*plot.width()/6.0;
        p.setPen(QPen(QColor("#162334"),1));
        p.drawLine(QPointF(x,plot.top()),QPointF(x,plot.bottom()));
    }
    f.setBold(true);p.setFont(f);p.setPen(tint);
    p.drawText(QRectF(plot.left(),0,plot.width(),22),Qt::AlignLeft|Qt::AlignVCenter,
               QString("%1 (%2)").arg(metricName(selectedMetric_),metricUnit(selectedMetric_)));
    p.setPen(QColor("#617895"));
    p.drawText(QRectF(plot.left(),plot.bottom()+5,plot.width()/2,20),Qt::AlignLeft,"12 s ←");
    p.drawText(QRectF(plot.center().x(),plot.bottom()+5,plot.width()/2,20),Qt::AlignRight,"现在");
    if(!st.valid){
        p.setPen(QColor("#5e7290"));
        p.drawText(plot,Qt::AlignCenter,"等待实时数据");
        return;
    }
    QPainterPath line;
    int count=0;
    QPointF first,last;
    for(const auto &point:history){
        if(point.first<now-windowMs||point.first>now)continue;
        const double x=plot.left()+plot.width()*double(point.first-(now-windowMs))/double(windowMs);
        const double y=plot.bottom()-plot.height()*(point.second-lo)/(hi-lo);
        const QPointF v(x,y);
        if(count==0){line.moveTo(v);first=v;}else line.lineTo(v);
        last=v; ++count;
    }
    if(count==0)return;
    QPainterPath fill=line;
    fill.lineTo(last.x(),plot.bottom());
    fill.lineTo(first.x(),plot.bottom());
    fill.closeSubpath();
    QColor transparent=tint;transparent.setAlpha(30);
    QLinearGradient shading(plot.topLeft(),plot.bottomLeft());
    shading.setColorAt(0,transparent);
    transparent.setAlpha(2);
    shading.setColorAt(1,transparent);
    p.fillPath(fill,shading);
    p.setPen(QPen(tint,1.8));
    p.drawPath(line);
}
