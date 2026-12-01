#include "PlotView.h"

PlotView::PlotView(QWidget* parent)
    : QWidget(parent)
{
}

void PlotView::setJob(const pv::Job&) { }
void PlotView::setShowTravel(bool) { }
void PlotView::fitToWindow() { }
void PlotView::paintEvent(QPaintEvent*) { }
void PlotView::wheelEvent(QWheelEvent*) { }
void PlotView::mousePressEvent(QMouseEvent*) { }
void PlotView::mouseMoveEvent(QMouseEvent*) { }
void PlotView::keyPressEvent(QKeyEvent*) { }
