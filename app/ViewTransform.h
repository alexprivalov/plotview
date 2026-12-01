#pragma once

#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QTransform>

#include <algorithm>
#include <cmath>

// Maps millimetres (Y up) to logical widget pixels (Y down).
struct ViewTransform {
    static constexpr double minScale = 0.001; // px per mm
    static constexpr double maxScale = 1000.0;

    double scale = 1.0; // px per mm
    QPointF offset; // widget position of the mm origin

    QPointF toScreen(QPointF mm) const { return { offset.x() + mm.x() * scale, offset.y() - mm.y() * scale }; }
    QPointF toWorld(QPointF px) const { return { (px.x() - offset.x()) / scale, (offset.y() - px.y()) / scale }; }
    QTransform qtransform() const { return { scale, 0, 0, -scale, offset.x(), offset.y() }; }

    void pan(QPointF delta) { offset += delta; }

    // Scales by `factor`, keeping the world point under `anchor` fixed.
    void zoomAt(QPointF anchor, double factor)
    {
        const QPointF world = toWorld(anchor);
        scale = std::clamp(scale * factor, minScale, maxScale);
        offset = anchor - QPointF(world.x() * scale, -world.y() * scale);
    }

    // Centres `world` in `viewport`, leaving `margin` px on each side.
    static ViewTransform fit(QRectF world, QSizeF viewport, double margin)
    {
        const double w = std::max(world.width(), 1.0); // a point or empty job: show 1 mm
        const double h = std::max(world.height(), 1.0);
        const double s = std::min((viewport.width() - 2 * margin) / w, (viewport.height() - 2 * margin) / h);
        ViewTransform t { std::clamp(s, minScale, maxScale), { } };
        t.offset = QPointF(viewport.width() / 2, viewport.height() / 2) - (t.toScreen(world.center()) - t.offset);
        return t;
    }
};

// Grid spacing in mm (1, 2, 5, 10, 20, ...) with lines at least `minPx` apart.
inline double gridStep(double scale, double minPx = 8.0)
{
    const double needed = std::max(minPx / scale, 1.0);
    const double decade = std::pow(10.0, std::floor(std::log10(needed)));
    for (double m : { 1.0, 2.0, 5.0 }) {
        if (m * decade >= needed) {
            return m * decade;
        }
    }
    return 10 * decade;
}
