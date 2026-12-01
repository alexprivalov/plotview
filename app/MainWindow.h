#pragma once

#include <QFutureWatcher>
#include <QMainWindow>

#include <memory>

class QLabel;
class QProgressBar;
class QPushButton;
class PlotView;
namespace pv {
struct Job;
class Sink;
}

// File > Open / Send, View > Show travel / Fit, an in-window error banner, and a progress bar
// with Cancel while a send runs on a worker thread.
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    struct SendResult {
        bool completed = false; // false: cancelled or failed
        QString error; // empty unless failed
    };

    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override; // cancels a running send and waits for it

    // Parses and shows `path`; on failure shows the error in the banner and clears the view.
    bool openFile(const QString& path);
    // Sends the open job to `path` on a worker thread; emits sendFinished when done.
    void startSend(const QString& path);

signals:
    void sendFinished(const MainWindow::SendResult& result);

private:
    void showError(const QString& message);
    void finishSend();

    PlotView* view_;
    QLabel* banner_;
    QProgressBar* progress_;
    QPushButton* cancel_;
    QAction* send_;
    QString lastDir_; // for the Open dialog

    std::shared_ptr<const pv::Job> job_; // shared with a running send
    std::shared_ptr<pv::Sink> sink_; // of the running send
    QFutureWatcher<SendResult> sending_;
};
