#include <QApplication>

#include "MainWindow.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    MainWindow window;
    if (const QStringList args = app.arguments(); args.size() > 1) {
        window.openFile(args[1]);
    }
    window.show();
    return app.exec();
}
