#include "PlotView.h"

#include <QKeyEvent>
#include <QPainter>
#include <QWheelEvent>

#include <cmath>

#include "plotview_bridge/ffi.h"

namespace {

constexpr int rerenderDelayMs = 80;
constexpr double fitMarginPx = 20;
constexpr double wheelZoomBase = 1.0015; // per 1/8 degree: one notch (120) zooms ~1.2x
constexpr double labelSpacingPx = 60;
constexpr double cutWidthPx = 1.5;
const QRectF emptyWorld(0, 0, 100, 100); // mm shown when there is nothing to fit

const QColor backgroundColor(255, 255, 255);
const QColor minorGridColor(236, 239, 243);
const QColor majorGridColor(212, 217, 224);
const QColor cutColor(20, 20, 30);
const QColor travelColor(110, 135, 175);
const QColor bboxColor(30, 120, 220);
const QColor rulerColor(245, 246, 248);
const QColor rulerTextColor(80, 85, 95);

QPointF toQt(pv::Point p) { return { p.x, p.y }; }

// Unlike QRectF::intersects, also true for zero-width/height rects (straight lines).
bool overlaps(const QRectF& a, const QRectF& b)
{
    return a.left() <= b.right() && b.left() <= a.right() && a.top() <= b.bottom() && b.top() <= a.bottom();
}

bool isMultiple(double value, double step) { return std::abs(std::remainder(value, step)) < step * 1e-6; }

// Calls f(v) for every multiple v of step in [lo, hi].
template <typename F>
void forEachMultiple(double lo, double hi, double step, F f)
{
    for (double i = std::ceil(lo / step); i * step <= hi; ++i) {
        f(i * step);
    }
}

struct GridSteps {
    double minor; // mm between grid lines / ruler ticks
    double major; // mm between labelled lines, a multiple of minor
};

GridSteps gridSteps(double scale)
{
    const double minor = gridStep(scale);
    double major = gridStep(scale, labelSpacingPx);
    while (!isMultiple(major, minor)) {
        major *= 2; // e.g. minor 2, major 5 -> 10
    }
    return { minor, major };
}

// Ruler ticks and labels along the painter's x axis, PlotView::rulerSize deep.
template <typename ToPx>
void drawTicks(QPainter& p, double fromMm, double toMm, GridSteps steps, ToPx toPx)
{
    const double r = PlotView::rulerSize;
    const double ascent = QFontMetricsF(p.font()).ascent();
    forEachMultiple(fromMm, toMm, steps.minor, [&](double mm) {
        const double x = toPx(mm);
        const bool labelled = isMultiple(mm, steps.major);
        p.drawLine(QPointF(x, r - (labelled ? r / 2 : r / 5)), QPointF(x, r));
        if (labelled) {
            p.drawText(QPointF(x + 2, ascent), QString::number(mm));
        }
    });
}

QPen cosmeticPen(const QColor& color, double width, Qt::PenStyle style = Qt::SolidLine)
{
    QPen pen(color, width, style);
    pen.setCosmetic(true);
    return pen;
}

} // namespace

PlotView::PlotView(QWidget* parent)
    : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    rerender_.setSingleShot(true);
    rerender_.setInterval(rerenderDelayMs);
    connect(&rerender_, &QTimer::timeout, this, [this] {
        cache_ = { };
        update();
    });
}

void PlotView::setJob(const pv::Job& job)
{
    cuts_.clear();
    for (size_t i = 0; i < job.cut_count(); ++i) {
        Cut cut;
        for (pv::Point p : job.cut(i)) {
            cut.points << toQt(p);
        }
        cut.bounds = cut.points.boundingRect();
        cuts_.push_back(std::move(cut));
    }
    travel_.clear();
    const rust::Slice<const pv::Point> travel = job.travel();
    for (size_t i = 0; i + 1 < travel.size(); i += 2) {
        travel_.emplace_back(toQt(travel[i]), toQt(travel[i + 1]));
    }
    const pv::Rect box = job.bbox();
    bbox_ = QRectF(toQt(box.min), toQt(box.max));
    fitToWindow();
    cache_ = { };
}

void PlotView::setShowTravel(bool show)
{
    showTravel_ = show;
    cache_ = { };
    update();
}

void PlotView::fitToWindow()
{
    const QRectF area(rulerSize, rulerSize, width() - rulerSize, height() - rulerSize);
    view_ = ViewTransform::fit(cuts_.empty() ? emptyWorld : bbox_, area.size(), fitMarginPx);
    view_.pan(area.topLeft());
    viewChanged();
}

void PlotView::viewChanged()
{
    update();
    rerender_.start();
}

QRectF PlotView::visibleWorld() const
{
    return QRectF(view_.toWorld({ 0, 0 }), view_.toWorld(QPointF(width(), height()))).normalized();
}

void PlotView::renderCache()
{
    const qreal dpr = devicePixelRatioF();
    cache_ = QImage(size() * dpr, QImage::Format_ARGB32_Premultiplied);
    cache_.setDevicePixelRatio(dpr);
    cache_.fill(Qt::transparent);
    cacheView_ = view_;

    QPainter p(&cache_);
    p.setRenderHint(QPainter::Antialiasing);
    p.setTransform(view_.qtransform());
    if (showTravel_) {
        p.setPen(cosmeticPen(travelColor, 1, Qt::DashLine));
        p.drawLines(travel_.data(), int(travel_.size()));
    }
    p.setPen(cosmeticPen(cutColor, cutWidthPx));
    const QRectF visible = visibleWorld();
    for (const Cut& cut : cuts_) {
        if (overlaps(cut.bounds, visible)) {
            p.drawPolyline(cut.points);
        }
    }
}

void PlotView::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), backgroundColor);
    drawGrid(p);
    drawBoundingBox(p); // under the cuts: its edges lie on the outermost ones

    const qreal dpr = devicePixelRatioF();
    if (cache_.isNull() || cache_.size() != size() * dpr || cache_.devicePixelRatio() != dpr) {
        renderCache();
    }
    // The cache may be from an older view: map it, re-rendering happens when the view is idle.
    const double k = view_.scale / cacheView_.scale;
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform, k != 1);
    p.translate(view_.offset);
    p.scale(k, k);
    p.translate(-cacheView_.offset);
    p.drawImage(QPointF(0, 0), cache_);
    p.restore();

    drawRulers(p);
}

void PlotView::drawGrid(QPainter& p) const
{
    const QRectF world = visibleWorld();
    const GridSteps steps = gridSteps(view_.scale);
    forEachMultiple(world.left(), world.right(), steps.minor, [&](double x) {
        p.setPen(isMultiple(x, steps.major) ? majorGridColor : minorGridColor);
        const double sx = view_.toScreen({ x, 0 }).x();
        p.drawLine(QPointF(sx, 0), QPointF(sx, height()));
    });
    forEachMultiple(world.top(), world.bottom(), steps.minor, [&](double y) {
        p.setPen(isMultiple(y, steps.major) ? majorGridColor : minorGridColor);
        const double sy = view_.toScreen({ 0, y }).y();
        p.drawLine(QPointF(0, sy), QPointF(width(), sy));
    });
}

void PlotView::drawBoundingBox(QPainter& p) const
{
    if (cuts_.empty()) {
        return;
    }
    const QRectF box = QRectF(view_.toScreen(bbox_.topLeft()), view_.toScreen(bbox_.bottomRight())).normalized();
    p.setPen(cosmeticPen(bboxColor, 1, Qt::DashLine));
    p.setBrush(Qt::NoBrush);
    p.drawRect(box);

    const QString label = QStringLiteral("%1 × %2 mm").arg(bbox_.width(), 0, 'f', 1).arg(bbox_.height(), 0, 'f', 1);
    const QFontMetricsF fm(p.font());
    const bool roomAbove = box.top() - fm.height() > rulerSize;
    const double baseline = roomAbove ? box.top() - fm.descent() - 2 : box.bottom() + fm.ascent() + 2;
    p.setPen(bboxColor);
    p.drawText(QPointF(box.left(), baseline), label);
}

void PlotView::drawRulers(QPainter& p) const
{
    const double r = rulerSize;
    p.fillRect(QRectF(0, 0, width(), r), rulerColor);
    p.fillRect(QRectF(0, 0, r, height()), rulerColor);
    p.setPen(majorGridColor);
    p.drawLine(QPointF(r, r), QPointF(width(), r));
    p.drawLine(QPointF(r, r), QPointF(r, height()));

    QFont font = p.font();
    font.setPointSizeF(font.pointSizeF() * 0.8);
    p.setFont(font);
    p.setPen(rulerTextColor);
    const QRectF world = visibleWorld();
    const GridSteps steps = gridSteps(view_.scale);

    p.save();
    p.setClipRect(QRectF(r, 0, width() - r, r));
    drawTicks(p, world.left(), world.right(), steps, [&](double x) { return view_.toScreen({ x, 0 }).x(); });
    p.restore();

    p.save(); // left ruler: the same ticks along a rotated axis (x points up)
    p.setClipRect(QRectF(0, r, r, height() - r));
    p.translate(0, height());
    p.rotate(-90);
    drawTicks(p, world.top(), world.bottom(), steps, [&](double y) { return height() - view_.toScreen({ 0, y }).y(); });
    p.restore();
}

void PlotView::wheelEvent(QWheelEvent* e)
{
    view_.zoomAt(e->position(), std::pow(wheelZoomBase, e->angleDelta().y()));
    viewChanged();
}

void PlotView::mousePressEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton) {
        dragFrom_ = e->position();
        setCursor(Qt::ClosedHandCursor);
    }
}

void PlotView::mouseMoveEvent(QMouseEvent* e)
{
    if (e->buttons() & Qt::LeftButton) {
        view_.pan(e->position() - dragFrom_);
        dragFrom_ = e->position();
        viewChanged();
    }
}

void PlotView::mouseReleaseEvent(QMouseEvent*) { unsetCursor(); }

void PlotView::keyPressEvent(QKeyEvent* e)
{
    if (e->key() == Qt::Key_F) {
        fitToWindow();
    } else {
        QWidget::keyPressEvent(e);
    }
}

void PlotView::resizeEvent(QResizeEvent*)
{
    if (cuts_.empty()) {
        fitToWindow(); // keep the empty grid sensibly placed
    }
}
