#include <QFile>
#include <QImage>
#include <QMouseEvent>
#include <QTest>
#include <QWheelEvent>

#include "PlotView.h"
#include "plotview/plotview.h"

// Timings on samples/big.plt (52,000 segments). Not part of ctest; run bench_plotview directly.
class BenchPlotView : public QObject {
    Q_OBJECT

    QByteArray bytes_;
    PlotView view_;
    QImage frame_;

    rust::Box<pv::Job> parse() const
    {
        auto job = pv::parse({ reinterpret_cast<const uint8_t*>(bytes_.constData()), size_t(bytes_.size()) });
        if (!job) {
            qFatal("%s", std::string(job.error().message).c_str());
        }
        return std::move(*job);
    }

    void moveMouse(QPointF to)
    {
        QMouseEvent move(QEvent::MouseMove, to, view_.mapToGlobal(to), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&view_, &move);
    }

private slots:
    void initTestCase()
    {
        QFile f(QStringLiteral(PV_SAMPLES_DIR "/big.plt"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        bytes_ = f.readAll();
        view_.resize(1600, 1000);
        view_.setJob(*parse());
        frame_ = QImage(view_.size() * view_.devicePixelRatioF(), QImage::Format_ARGB32_Premultiplied);
        frame_.setDevicePixelRatio(view_.devicePixelRatioF());
    }

    void parseBig()
    {
        QBENCHMARK { parse(); }
    }

    void setJob()
    {
        const auto job = parse();
        QBENCHMARK { view_.setJob(*job); }
    }

    void fullRender()
    {
        QBENCHMARK
        {
            view_.setShowTravel(true); // drops the cache
            view_.render(&frame_);
        }
    }

    void panFrame()
    {
        view_.render(&frame_); // warm cache
        QTest::mousePress(&view_, Qt::LeftButton, { }, { 800, 500 });
        int step = 0;
        QBENCHMARK
        {
            moveMouse(QPointF(800 + (++step % 50), 500));
            view_.render(&frame_);
        }
        QTest::mouseRelease(&view_, Qt::LeftButton);
    }

    void zoomFrame()
    {
        view_.render(&frame_); // warm cache
        int step = 0;
        QBENCHMARK
        {
            const QPointF at(800, 500);
            const int delta = (++step % 2) ? 120 : -120; // in and out: the scale stays bounded
            QWheelEvent wheel(at, view_.mapToGlobal(at), { }, { 0, delta }, Qt::NoButton, Qt::NoModifier,
                Qt::NoScrollPhase, false);
            QApplication::sendEvent(&view_, &wheel);
            view_.render(&frame_);
        }
    }
};

QTEST_MAIN(BenchPlotView)
#include "bench_plotview.moc"
