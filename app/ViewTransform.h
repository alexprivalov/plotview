#pragma once

#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QTransform>

// Maps millimetres (Y up) to logical widget pixels (Y down).
struct ViewTransform {
    static constexpr double minScale = 0.001; // px per mm
    static constexpr double maxScale = 1000.0;

    double scale = 1.0; // px per mm
    QPointF offset; // widget position of the mm origin

    QPointF toScreen(QPointF) const { return {}; }
    QPointF toWorld(QPointF) const { return {}; }
    QTransform qtransform() const { return {}; }
    void pan(QPointF) { }
    // Scales by `factor`, keeping the world point under `anchor` fixed.
    void zoomAt(QPointF, double) { }
    // Centres `world` in `viewport`, leaving `margin` px on each side.
    static ViewTransform fit(QRectF, QSizeF, double) { return {}; }
};

// Grid spacing in mm (1, 2, 5, 10, 20, ...) with lines at least `minPx` apart.
inline double gridStep(double, double = 8.0) { return 0; }
