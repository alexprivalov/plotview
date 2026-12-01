#include "MainWindow.h"

#include <QAction>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QMenuBar>
#include <QProgressBar>
#include <QPromise>
#include <QPushButton>
#include <QStatusBar>
#include <QToolBar>
#include <QVBoxLayout>
#include <QtConcurrent>

#include <stdexcept>

#include "PlotView.h"
#include "plotview/plotview.h"
#include "plotview/sink.h"

namespace {

constexpr uint32_t chunkDelayMs = 10; // simulated serial port
constexpr int progressSteps = 1000;
const QString fileFilter = QObject::tr("Plotter files (*.plt *.hpgl);;All files (*)");
const QString bannerStyle = QStringLiteral("background: #fde8e8; color: #9b1c1c; padding: 6px 10px;");

// Ownership moves from rust::Box to the shared_ptr; the deleter hands it back to Rust.
std::shared_ptr<const pv::Job> share(rust::Box<pv::Job> job)
{
    return { job.into_raw(), [](const pv::Job* j) { rust::Box<pv::Job>::from_raw(const_cast<pv::Job*>(j)); } };
}

// Runs on a worker thread.
void sendToFile(QPromise<MainWindow::SendResult>& promise, std::shared_ptr<const pv::Job> job,
    std::shared_ptr<pv::Sink> sink, QString path)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        promise.addResult({ false, file.errorString() });
        return;
    }
    sink->onWrite = [&](rust::Slice<const uint8_t> chunk) {
        const auto size = qint64(chunk.size());
        if (file.write(reinterpret_cast<const char*>(chunk.data()), size) != size || !file.flush()) {
            throw std::runtime_error(file.errorString().toStdString());
        }
    };
    promise.setProgressRange(0, progressSteps);
    sink->onProgress = [&](size_t sent, size_t total) { promise.setProgressValue(int(sent * progressSteps / total)); };
    try {
        promise.addResult({ job->send(*sink, chunkDelayMs), { } });
    } catch (const rust::Error& e) {
        promise.addResult({ false, QString::fromUtf8(e.what()) });
    }
}

} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , view_(new PlotView)
    , banner_(new QLabel)
    , progress_(new QProgressBar)
    , cancel_(new QPushButton(tr("Cancel")))
    , send_(new QAction(tr("&Send…"), this))
{
    banner_->setObjectName("errorBanner");
    banner_->setStyleSheet(bannerStyle);
    banner_->setWordWrap(true);
    banner_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    banner_->hide();

    auto* central = new QWidget;
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(banner_);
    layout->addWidget(view_, 1);
    setCentralWidget(central);

    auto* open = new QAction(tr("&Open…"), this);
    open->setObjectName("actionOpen");
    open->setShortcut(QKeySequence::Open);
    connect(open, &QAction::triggered, this, [this] {
        const QString path = QFileDialog::getOpenFileName(this, tr("Open plotter file"), lastDir_, fileFilter);
        if (!path.isEmpty()) {
            openFile(path);
        }
    });

    send_->setObjectName("actionSend");
    send_->setEnabled(false);
    connect(send_, &QAction::triggered, this, [this] {
        const QString path = QFileDialog::getSaveFileName(this, tr("Send to file (simulated cutter)"), lastDir_);
        if (!path.isEmpty()) {
            startSend(path);
        }
    });

    auto* showTravel = new QAction(tr("Show &travel moves"), this);
    showTravel->setObjectName("actionShowTravel");
    showTravel->setCheckable(true);
    showTravel->setChecked(true);
    connect(showTravel, &QAction::toggled, view_, &PlotView::setShowTravel);

    auto* fit = new QAction(tr("&Fit to window"), this);
    fit->setObjectName("actionFit");
    fit->setShortcut(Qt::Key_F);
    connect(fit, &QAction::triggered, view_, &PlotView::fitToWindow);

    QMenu* fileMenu = menuBar()->addMenu(tr("&File"));
    fileMenu->addAction(open);
    fileMenu->addAction(send_);
    QMenu* viewMenu = menuBar()->addMenu(tr("&View"));
    viewMenu->addAction(showTravel);
    viewMenu->addAction(fit);

    QToolBar* toolbar = addToolBar(tr("Main"));
    toolbar->setMovable(false);
    toolbar->addAction(open);
    toolbar->addAction(send_);
    toolbar->addAction(fit);

    progress_->setObjectName("sendProgress");
    progress_->setRange(0, progressSteps);
    progress_->setMaximumWidth(240);
    progress_->hide();
    cancel_->setObjectName("cancelSend");
    cancel_->hide();
    statusBar()->addPermanentWidget(progress_);
    statusBar()->addPermanentWidget(cancel_);
    connect(cancel_, &QPushButton::clicked, this, [this] { sink_->cancel = true; });
    connect(&sending_, &QFutureWatcher<SendResult>::progressValueChanged, progress_, &QProgressBar::setValue);
    connect(&sending_, &QFutureWatcher<SendResult>::finished, this, &MainWindow::finishSend);

    setWindowTitle("plotview");
    resize(1100, 750);
}

MainWindow::~MainWindow()
{
    if (sending_.isRunning()) {
        sink_->cancel = true;
        sending_.waitForFinished();
    }
}

bool MainWindow::openFile(const QString& path)
{
    const QFileInfo info(path);
    lastDir_ = info.absolutePath();
    setWindowTitle(QStringLiteral("plotview — %1").arg(info.fileName()));

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        showError(tr("Cannot open %1: %2").arg(info.fileName(), file.errorString()));
        return false;
    }
    const QByteArray bytes = file.readAll();
    auto job = pv::parse({ reinterpret_cast<const uint8_t*>(bytes.constData()), size_t(bytes.size()) });
    if (!job) {
        showError(QStringLiteral("%1: %2").arg(info.fileName(), QString::fromStdString(std::string(job.error().message))));
        return false;
    }
    banner_->hide();
    view_->setJob(**job);
    job_ = share(std::move(*job));
    send_->setEnabled(!sending_.isRunning());
    return true;
}

void MainWindow::showError(const QString& message)
{
    banner_->setText(message);
    banner_->show();
    view_->clear();
    job_.reset();
    send_->setEnabled(false);
}

void MainWindow::startSend(const QString& path)
{
    if (!job_ || sending_.isRunning()) {
        return;
    }
    sink_ = std::make_shared<pv::Sink>();
    sending_.setFuture(QtConcurrent::run(sendToFile, job_, sink_, path));
    send_->setEnabled(false);
    progress_->setValue(0);
    progress_->show();
    cancel_->show();
    statusBar()->showMessage(tr("Sending to %1…").arg(QFileInfo(path).fileName()));
}

void MainWindow::finishSend()
{
    const SendResult result = sending_.result();
    progress_->hide();
    cancel_->hide();
    send_->setEnabled(bool(job_));
    if (result.completed) {
        statusBar()->showMessage(tr("Sent"), 5000);
    } else if (result.error.isEmpty()) {
        statusBar()->showMessage(tr("Cancelled, knife lifted (PU;)"), 5000);
    } else {
        statusBar()->showMessage(tr("Send failed: %1").arg(result.error));
    }
    emit sendFinished(result);
}
