#include <QApplication>
#include <QFont>
#include "MainWindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setStyle("Fusion");
    app.setFont(QFont("Segoe UI", 10));
    MainWindow window;
    window.show();
    return app.exec();
}
