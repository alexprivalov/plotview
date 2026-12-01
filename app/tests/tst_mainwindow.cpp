#include <QAction>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QSignalSpy>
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
        auto* send = w.findChild<QAction*>("actionSend");
        QVERIFY(open && fit && travel && send);
        QVERIFY(!send->isEnabled()); // nothing to send yet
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

    void sendWritesWholeJob()
    {
        MainWindow w;
        const QByteArray hpgl = "IN;SP1;PU400,400;PD2400,400,1400,2132,400,400;PU0,0;";
        QVERIFY(w.openFile(write("ok.plt", hpgl)));
        QSignalSpy finished(&w, &MainWindow::sendFinished);
        const QString out = dir_.filePath("out.hpgl");
        w.startSend(out);
        QVERIFY(finished.wait(5000));
        QVERIFY(finished[0][0].value<MainWindow::SendResult>().completed);
        QFile f(out);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), hpgl);
    }

    void cancelStopsAndLiftsKnife()
    {
        MainWindow w;
        QByteArray hpgl = "IN;PD0,0";
        for (int i = 1; i < 3000; ++i) {
            hpgl += "," + QByteArray::number(i % 400) + "," + QByteArray::number(i);
        }
        QVERIFY(w.openFile(write("long.plt", hpgl + ";")));
        auto* progress = w.findChild<QProgressBar*>("sendProgress");
        auto* cancel = w.findChild<QPushButton*>("cancelSend");
        QSignalSpy finished(&w, &MainWindow::sendFinished);
        const QString out = dir_.filePath("out.hpgl");
        w.startSend(out);
        QVERIFY(!progress->isHidden() && !cancel->isHidden());
        QTRY_VERIFY(progress->value() > 0); // the UI thread keeps processing events
        cancel->click();
        QVERIFY(finished.wait(5000));
        QVERIFY(!finished[0][0].value<MainWindow::SendResult>().completed);
        QVERIFY(progress->isHidden());
        QFile f(out);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray sent = f.readAll();
        QVERIFY(sent.endsWith("PU;"));
        QVERIFY(sent.size() < hpgl.size());
    }

    void sendFailureIsReported()
    {
        MainWindow w;
        QVERIFY(w.openFile(write("ok.plt", "PD40,0;")));
        QSignalSpy finished(&w, &MainWindow::sendFinished);
        w.startSend(dir_.filePath("missing-dir/out.hpgl"));
        QVERIFY(finished.wait(5000));
        QVERIFY(!finished[0][0].value<MainWindow::SendResult>().error.isEmpty());
    }
};

QTEST_MAIN(TestMainWindow)
#include "tst_mainwindow.moc"
