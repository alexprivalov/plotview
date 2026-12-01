#include <QTest>

#include <cmath>

#include "ViewTransform.h"

namespace {

bool near(QPointF a, QPointF b) { return std::abs(a.x() - b.x()) < 1e-9 && std::abs(a.y() - b.y()) < 1e-9; }

ViewTransform sample() { return { 3.5, { 120, 480 } }; }

} // namespace

class TestViewTransform : public QObject {
    Q_OBJECT

private slots:
    void roundTrip()
    {
        const ViewTransform t = sample();
        for (QPointF p : { QPointF(0, 0), QPointF(12.5, -7), QPointF(-300, 1e4) }) {
            QVERIFY(near(t.toWorld(t.toScreen(p)), p));
        }
    }

    void yPointsUp()
    {
        const ViewTransform t = sample();
        QVERIFY(t.toScreen({ 0, 10 }).y() < t.toScreen({ 0, 0 }).y());
        QVERIFY(t.toScreen({ 10, 0 }).x() > t.toScreen({ 0, 0 }).x());
    }

    void qtransformMatches()
    {
        const ViewTransform t = sample();
        const QPointF p(42, -17);
        QVERIFY(near(t.qtransform().map(p), t.toScreen(p)));
    }

    void panShiftsScreen()
    {
        ViewTransform t = sample();
        const QPointF before = t.toScreen({ 5, 5 });
        t.pan({ 10, -20 });
        QVERIFY(near(t.toScreen({ 5, 5 }), before + QPointF(10, -20)));
    }

    void zoomKeepsPointUnderCursor()
    {
        ViewTransform t = sample();
        const QPointF cursor(333, 77);
        const QPointF world = t.toWorld(cursor);
        t.zoomAt(cursor, 1.25);
        QCOMPARE(t.scale, 3.5 * 1.25);
        QVERIFY(near(t.toWorld(cursor), world));
    }

    void zoomIsClamped()
    {
        ViewTransform t = sample();
        for (int i = 0; i < 100; ++i) {
            t.zoomAt({ }, 10);
        }
        QCOMPARE(t.scale, ViewTransform::maxScale);
        for (int i = 0; i < 100; ++i) {
            t.zoomAt({ }, 0.1);
        }
        QCOMPARE(t.scale, ViewTransform::minScale);
    }

    void fitCentresWithMargin()
    {
        const QRectF world(10, 10, 115, 50); // two-shapes.plt bbox
        const ViewTransform t = ViewTransform::fit(world, { 800, 600 }, 20);
        QCOMPARE(t.scale, (800.0 - 40) / 115); // width-limited
        QVERIFY(near(t.toScreen(world.center()), { 400, 300 }));
        const QRectF onScreen = QRectF(t.toScreen(world.topLeft()), t.toScreen(world.bottomRight())).normalized();
        QVERIFY(QRectF(20, 20, 760, 560).adjusted(-1e-9, -1e-9, 1e-9, 1e-9).contains(onScreen));
    }

    void fitHandlesZeroSize()
    {
        const ViewTransform t = ViewTransform::fit({ 5, 5, 0, 0 }, { 800, 600 }, 20);
        QVERIFY(std::isfinite(t.scale) && t.scale > 0);
        QVERIFY(near(t.toScreen({ 5, 5 }), { 400, 300 }));
    }

    void gridStepIsOneTwoFive()
    {
        QCOMPARE(gridStep(10), 1.0); // 1 mm = 10 px
        QCOMPARE(gridStep(100), 1.0); // never below 1 mm
        QCOMPARE(gridStep(1), 10.0); // 8 mm needed -> 10
        QCOMPARE(gridStep(0.3), 50.0); // 26.7 mm needed -> 50
        QCOMPARE(gridStep(0.05), 200.0); // 160 mm needed -> 200
    }
};

QTEST_APPLESS_MAIN(TestViewTransform)
#include "tst_viewtransform.moc"
