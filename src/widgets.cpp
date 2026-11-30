#include "widgets.h"
#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <algorithm>

GaugeWidget::GaugeWidget(const QString&t,const QString&u,double lo,double hi,QWidget*p):QWidget(p),title_(t),unit_(u),min_(lo),max_(hi){setMinimumSize(170,190);}
void GaugeWidget::setValue(double v){value_=v;update();}
void GaugeWidget::setRange(double lo,double hi){min_=lo;max_=hi;update();}
void GaugeWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(),QColor("#101827"));
    const QPointF c(width()/2.0,height()*0.51);const double r=qMin(width()*0.39,height()*0.34);
    p.setPen(QPen(QColor("#26364c"),10,Qt::SolidLine,Qt::RoundCap));p.drawArc(QRectF(c.x()-r,c.y()-r,r*2,r*2),225*16,-270*16);
    const double ratio=qBound(0.0,(value_-min_)/(max_-min_),1.0);
    p.setPen(QPen(QColor("#58cbe8"),10,Qt::SolidLine,Qt::RoundCap));p.drawArc(QRectF(c.x()-r,c.y()-r,r*2,r*2),225*16,int(-270*16*ratio));
    for(int i=0;i<=6;++i){double a=qDegreesToRadians(225.0-i*45.0);QPointF a1(c.x()+qCos(a)*(r-5),c.y()-qSin(a)*(r-5));QPointF a2(c.x()+qCos(a)*(r-17),c.y()-qSin(a)*(r-17));p.setPen(QPen(QColor("#50627d"),2));p.drawLine(a1,a2);}
    const double angle=qDegreesToRadians(225.0-270.0*ratio);p.setPen(QPen(QColor("#e6eefb"),2.5));p.drawLine(c,QPointF(c.x()+qCos(angle)*(r-24),c.y()-qSin(angle)*(r-24)));p.setBrush(QColor("#dce8f8"));p.setPen(Qt::NoPen);p.drawEllipse(c,4,4);
    p.setPen(QColor("#f1f6ff"));QFont f=p.font();f.setBold(true);f.setPointSize(18);p.setFont(f);p.drawText(QRect(0,int(c.y()+18),width(),30),Qt::AlignCenter,QString::number(value_,'f',1));
    f.setPointSize(9);f.setBold(false);p.setFont(f);p.setPen(QColor("#8ca2c1"));p.drawText(QRect(0,height()-30,width(),20),Qt::AlignCenter,title_+"  "+unit_);
    p.drawText(QRect(8,int(c.y()+r-10),45,18),Qt::AlignLeft,QString::number(min_,'g',3));p.drawText(QRect(width()-53,int(c.y()+r-10),45,18),Qt::AlignRight,QString::number(max_,'g',3));
}
WaveformWidget::WaveformWidget(QWidget*p):QWidget(p){setMinimumHeight(260);}
void WaveformWidget::setSeriesName(const QString&n,const QString&u){name_=n;unit_=u;values_.clear();update();}
void WaveformWidget::appendValue(double v){values_.append(v);if(values_.size()>600)values_.remove(0,values_.size()-600);update();}
void WaveformWidget::clear(){values_.clear();update();}
void WaveformWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.fillRect(rect(),QColor("#0b1220"));
    const QRectF plot=rect().adjusted(54,28,-18,-34);
    p.setPen(QColor("#3c526e"));p.drawText(12,19,name_+" ("+unit_+")");
    for(int i=0;i<=5;++i){double y=plot.top()+plot.height()*i/5.0;p.setPen(QColor("#1c2a3d"));p.drawLine(QPointF(plot.left(),y),QPointF(plot.right(),y));}
    for(int i=0;i<=6;++i){double x=plot.left()+plot.width()*i/6.0;p.setPen(QColor("#172438"));p.drawLine(QPointF(x,plot.top()),QPointF(x,plot.bottom()));}
    if(values_.size()<2)return;
    auto mm=std::minmax_element(values_.cbegin(),values_.cend());double lo=*mm.first,hi=*mm.second;if(qFuzzyCompare(lo,hi)){lo-=1;hi+=1;}
    QPainterPath path;for(int i=0;i<values_.size();++i){double x=plot.left()+plot.width()*i/(values_.size()-1);double y=plot.bottom()-(values_[i]-lo)/(hi-lo)*plot.height();if(i==0)path.moveTo(x,y);else path.lineTo(x,y);}
    p.setPen(QPen(QColor("#5bcce9"),2));p.drawPath(path);
    p.setPen(QColor("#8ca2c1"));p.drawText(QRectF(plot.left(),plot.bottom()+7,plot.width(),18),Qt::AlignLeft,"历史数据");p.drawText(QRectF(plot.left(),plot.bottom()+7,plot.width(),18),Qt::AlignRight,"当前");
}
