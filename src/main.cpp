#include "mainwindow.h"
#include <QApplication>
#include <QFont>
#include <QIcon>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("MotorDebuggingSoftware");
    QApplication::setOrganizationName("JYFFF96");
    app.setFont(QFont("Microsoft YaHei UI", 9));
    app.setWindowIcon(QIcon(":/icons/app.ico"));
    MainWindow window;
    window.show();
    return app.exec();
}
