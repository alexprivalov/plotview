#pragma once

#include <QMainWindow>

class QLabel;
class PlotView;

// File > Open, View > Show travel / Fit, and an in-window error banner.
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

    // Parses and shows `path`; on failure shows the error in the banner and clears the view.
    bool openFile(const QString& path);

private:
    void showError(const QString& message);

    PlotView* view_;
    QLabel* banner_;
    QString lastDir_; // for the Open dialog
};
