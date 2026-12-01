#include "MainWindow.h"

#include <QAction>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QMenuBar>
#include <QToolBar>
#include <QVBoxLayout>

#include "PlotView.h"
#include "plotview/plotview.h"

namespace {

const QString fileFilter = QObject::tr("Plotter files (*.plt *.hpgl);;All files (*)");
const QString bannerStyle = QStringLiteral("background: #fde8e8; color: #9b1c1c; padding: 6px 10px;");

} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , view_(new PlotView)
    , banner_(new QLabel)
    , progress_(nullptr)
    , cancel_(nullptr)
    , send_(nullptr)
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

    auto* showTravel = new QAction(tr("Show &travel moves"), this);
    showTravel->setObjectName("actionShowTravel");
    showTravel->setCheckable(true);
    showTravel->setChecked(true);
    connect(showTravel, &QAction::toggled, view_, &PlotView::setShowTravel);

    auto* fit = new QAction(tr("&Fit to window"), this);
    fit->setObjectName("actionFit");
    fit->setShortcut(Qt::Key_F);
    connect(fit, &QAction::triggered, view_, &PlotView::fitToWindow);

    menuBar()->addMenu(tr("&File"))->addAction(open);
    QMenu* viewMenu = menuBar()->addMenu(tr("&View"));
    viewMenu->addAction(showTravel);
    viewMenu->addAction(fit);

    QToolBar* toolbar = addToolBar(tr("Main"));
    toolbar->setMovable(false);
    toolbar->addAction(open);
    toolbar->addAction(fit);

    setWindowTitle("plotview");
    resize(1100, 750);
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
    return true;
}

MainWindow::~MainWindow() = default;

void MainWindow::startSend(const QString&) { }

void MainWindow::finishSend() { }

void MainWindow::showError(const QString& message)
{
    banner_->setText(message);
    banner_->show();
    view_->clear();
}
