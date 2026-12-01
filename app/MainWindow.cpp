#include "MainWindow.h"

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , view_(nullptr)
    , banner_(nullptr)
{
}

bool MainWindow::openFile(const QString&) { return false; }

void MainWindow::showError(const QString&) { }
