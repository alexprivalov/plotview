#include <QTest>

#include <cmath>
#include <string_view>

#include "PlotView.h"
#include "plotview/plotview.h"

namespace {

rust::Box<pv::Job> job(std::string_view hpgl)
{
    auto j = pv::parse({ reinterpret_cast<const uint8_t*>(hpgl.data()), hpgl.size() });
    if (!j) {
        qFatal("%s", std::string(j.error().message).c_str());
    }
    return std::move(*j);
}

// two-shapes.plt: bbox 10..125 x 10..60 mm.
constexpr std::string_view twoShapes = "IN;SP1;PU400,400;PD2400,400,1400,2132,400,400;"
                                       "PU3000,400;PD5000,400,5000,2400,3000,2400,3000,400;PU0,0;";

bool near(QPointF a, QPointF b) { return std::abs(a.x() - b.x()) < 1e-6 && std::abs(a.y() - b.y()) < 1e-6; }

bool isDark(QColor c) { return c.lightness() < 100; }

// The device pixel containing logical point p.
QColor pixelAt(const QImage& img, QPointF p)
{
    const qreal dpr = img.devicePixelRatio();
    return img.pixelColor(int(std::floor(p.x() * dpr)), int(std::floor(p.y() * dpr)));
}

} // namespace

class TestPlotView : public QObject {
    Q_OBJECT

    PlotView view_;

private slots:
    void init()
    {
        view_.resize(800, 600);
        view_.setJob(*job(twoShapes));
    }

    void setJobFitsBoundingBox()
    {
        const ViewTransform& t = view_.view();
        const QPointF centre = t.toScreen({ 67.5, 35 });
        // Centred in the area right of / below the rulers.
        const double r = PlotView::rulerSize;
        QVERIFY(near(centre, { r + (800 - r) / 2, r + (600 - r) / 2 }));
        QVERIFY(t.toScreen({ 10, 60 }).x() > r && t.toScreen({ 125, 10 }).x() < 800);
    }

    void wheelZoomsAtCursor()
    {
        const QPointF cursor(300, 200);
        const QPointF world = view_.view().toWorld(cursor);
        const double scale = view_.view().scale;
        QWheelEvent wheel(cursor, view_.mapToGlobal(cursor), { }, { 0, 120 }, Qt::NoButton, Qt::NoModifier,
            Qt::NoScrollPhase, false);
        QApplication::sendEvent(&view_, &wheel);
        QVERIFY(view_.view().scale > scale);
        QVERIFY(near(view_.view().toWorld(cursor), world));
    }

    void dragPans()
    {
        const QPointF before = view_.view().toScreen({ 10, 10 });
        QTest::mousePress(&view_, Qt::LeftButton, { }, { 100, 100 });
        QMouseEvent move(QEvent::MouseMove, QPointF(130, 80), view_.mapToGlobal(QPointF(130, 80)), Qt::NoButton,
            Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&view_, &move);
        QTest::mouseRelease(&view_, Qt::LeftButton, { }, { 130, 80 });
        QVERIFY(near(view_.view().toScreen({ 10, 10 }), before + QPointF(30, -20)));
    }

    void keyFRefits()
    {
        const ViewTransform fitted = view_.view();
        QTest::mouseClick(&view_, Qt::LeftButton);
        QWheelEvent wheel({ 10, 10 }, { }, { }, { 0, -480 }, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(&view_, &wheel);
        QVERIFY(view_.view().scale != fitted.scale);
        QTest::keyClick(&view_, Qt::Key_F);
        QCOMPARE(view_.view().scale, fitted.scale);
        QVERIFY(near(view_.view().offset, fitted.offset));
    }

    void drawsCutsAndTravel()
    {
        const ViewTransform& t = view_.view();
        const QPointF cut = t.toScreen({ 100, 10 }); // square's bottom edge
        const QPointF inside = t.toScreen({ 100, 35 });

        const QImage withTravel = view_.grab().toImage();
        QVERIFY(isDark(pixelAt(withTravel, cut)));
        QVERIFY(!isDark(pixelAt(withTravel, inside)));

        view_.setShowTravel(false);
        const QImage withoutTravel = view_.grab().toImage();
        QVERIFY(withoutTravel != withTravel); // travel is dashed: compare images, not a pixel
        QVERIFY(isDark(pixelAt(withoutTravel, cut)));
        view_.setShowTravel(true);
    }
};

QTEST_MAIN(TestPlotView)
#include "tst_plotview.moc"
