#pragma once

#include <QImage>
#include <QLineF>
#include <QPolygonF>
#include <QTimer>
#include <QWidget>

#include <vector>

#include "ViewTransform.h"
#include "plotview_bridge/ffi.h"

// Draws a job: cut paths, travel moves, mm grid, rulers and bounding box. Wheel zooms at the
// cursor, left-drag pans, F fits. Cuts and travel are cached in an image that is only
// re-rendered once the view stops changing.
class PlotView : public QWidget {
    Q_OBJECT

public:
    static constexpr int rulerSize = 22; // px

    explicit PlotView(QWidget* parent = nullptr);

    void setJob(const pv::Job& job); // copies the geometry and fits it
    void setShowTravel(bool show);
    void fitToWindow();
    const ViewTransform& view() const { return view_; }

protected:
    void paintEvent(QPaintEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void keyPressEvent(QKeyEvent*) override;

private:
    struct Cut {
        QPolygonF points; // mm
        QRectF bounds;
    };

    std::vector<Cut> cuts_;
    std::vector<QLineF> travel_; // mm
    QRectF bbox_; // mm, Y up; null if no cuts
    bool showTravel_ = true;

    ViewTransform view_;
    QPointF dragFrom_;

    QImage cache_; // cuts and travel rendered with cacheView_
    ViewTransform cacheView_;
    QTimer rerender_;
};
