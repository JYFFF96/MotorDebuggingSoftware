#include "mainwindow.h"
#include <QApplication>
#include <QFont>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("MotorDebuggingSoftware");
    QApplication::setOrganizationName("JYFFF96");
    app.setFont(QFont("Microsoft YaHei UI", 9));
    MainWindow window;
    window.show();
    return app.exec();
}
