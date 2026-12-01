#include <QApplication>
#include <QMainWindow>

#include "plotview_bridge/ffi.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QMainWindow w;
    const auto v = pv::version();
    w.setWindowTitle(QStringLiteral("plotview %1").arg(QString::fromUtf8(v.data(), qsizetype(v.size()))));
    w.resize(1000, 700);
    w.show();
    return app.exec();
}
