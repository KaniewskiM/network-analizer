#include "mainwindow.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    // Enable High DPI scaling for older Qt versions if compiling on Qt 5
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif

    QApplication a(argc, argv);
    MainWindow w;
    w.show();
    return a.exec();
}
