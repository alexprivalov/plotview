#include <QAction>
#include <QLabel>
#include <QTemporaryDir>
#include <QTest>

#include "MainWindow.h"
#include "PlotView.h"

class TestMainWindow : public QObject {
    Q_OBJECT

    QTemporaryDir dir_;

    QString write(const QString& name, const QByteArray& hpgl)
    {
        QFile f(dir_.filePath(name));
        if (!f.open(QIODevice::WriteOnly) || f.write(hpgl) != hpgl.size()) {
            qFatal("cannot write %s", qPrintable(f.fileName()));
        }
        return f.fileName();
    }

    static QLabel* banner(const MainWindow& w) { return w.findChild<QLabel*>("errorBanner"); }

private slots:
    void opensValidFile()
    {
        MainWindow w;
        QVERIFY(w.openFile(write("two-shapes.plt", "IN;PU400,400;PD2400,400,1400,2132,400,400;")));
        QVERIFY(banner(w)->isHidden());
        QVERIFY(w.windowTitle().contains("two-shapes.plt"));
    }

    void brokenFileShowsErrorWithOffset()
    {
        MainWindow w;
        QVERIFY(!w.openFile(write("broken.plt", "IN;PU0,0;PD4000,0,4000;ZZ12;")));
        QVERIFY(!banner(w)->isHidden());
        QVERIFY(banner(w)->text().contains("broken.plt"));
        QVERIFY(banner(w)->text().contains("at byte 9"));
    }

    void errorClearsAfterValidFile()
    {
        MainWindow w;
        w.openFile(write("broken.plt", "ZZ;"));
        QVERIFY(w.openFile(write("ok.plt", "PD40,0;")));
        QVERIFY(banner(w)->isHidden());
    }

    void missingFileShowsError()
    {
        MainWindow w;
        QVERIFY(!w.openFile(dir_.filePath("nope.plt")));
        QVERIFY(banner(w)->text().contains("nope.plt"));
    }

    void actionsExist()
    {
        MainWindow w;
        auto* open = w.findChild<QAction*>("actionOpen");
        auto* fit = w.findChild<QAction*>("actionFit");
        auto* travel = w.findChild<QAction*>("actionShowTravel");
        QVERIFY(open && fit && travel);
        QCOMPARE(open->shortcut(), QKeySequence(QKeySequence::Open));
        QCOMPARE(fit->shortcut(), QKeySequence(Qt::Key_F));
        QVERIFY(travel->isCheckable() && travel->isChecked());
    }

    void fitActionRefits()
    {
        MainWindow w;
        w.resize(800, 600);
        w.openFile(write("ok.plt", "PD4000,0,4000,4000;"));
        auto* view = w.findChild<PlotView*>();
        const double fitted = view->view().scale;
        QWheelEvent wheel({ 100, 100 }, { }, { }, { 0, 240 }, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(view, &wheel);
        QVERIFY(view->view().scale != fitted);
        w.findChild<QAction*>("actionFit")->trigger();
        QCOMPARE(view->view().scale, fitted);
    }
};

QTEST_MAIN(TestMainWindow)
#include "tst_mainwindow.moc"
