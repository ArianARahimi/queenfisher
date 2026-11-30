#include "MainWindow.h"
#include "AboutPage.h"
#include "AppSettings.h"
#include "DownloadPage.h"
#include "LibraryPage.h"
#include "SettingsPage.h"
#include "Theme.h"
#ifdef QUEENFISHER_X11
#include "X11Activation.h"
#endif
#include "core/AppUpdate.h"
#include "core/Deno.h"
#include "core/Ffmpeg.h"
#include "core/Library.h"
#include "core/Tools.h"
#include "core/YtDlpEngine.h"

#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QScreen>
#include <QSettings>
#include <QStandardPaths>
#include <QStatusBar>
#include <QSystemTrayIcon>
#include <QTabWidget>
#include <QTimer>
#include <QUrl>
#include <QWindow>

#include <memory>

#pragma region Window and menus
MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle("Queenfisher");
    setWindowIcon(QIcon(":/queenfisher.png"));
    setMinimumSize(900, 600);
    if (!restoreGeometry(QSettings().value("window").toByteArray())) {   // size and place from last time
        // First run: 1100 x 760, or less on a small screen so the whole window fits.
        const QRect screen = QGuiApplication::primaryScreen()->availableGeometry();
        resize(qMin(1100, screen.width() - 40), qMin(760, screen.height() - 60));
    }

    const QString data = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    engine_ = new YtDlpEngine(data, this);
    library_ = new Library(data + "/library.json", this);

    engine_->askNightly = [this] {
        QMessageBox box(QMessageBox::Question, "yt-dlp nightly", "A newer yt-dlp didn't fix this download.", QMessageBox::NoButton, this);
        box.setInformativeText("Try yt-dlp's nightly build? It gets site fixes first and is checked the same way. "
                               "Queenfisher goes back to the regular release once that catches up.");
        QPushButton *yes = box.addButton("Try Nightly", QMessageBox::AcceptRole);
        box.setDefaultButton(box.addButton("Not Now", QMessageBox::RejectRole));   // Enter and Esc say no
        box.setEscapeButton(box.defaultButton());
        box.exec();
        return box.clickedButton() == yes;
    };
    ffmpeg_ = new Ffmpeg(data, this);
    deno_ = new Deno(data, this);
    downloads_ = new DownloadPage(engine_, library_, ffmpeg_, deno_);
    tabs_ = new QTabWidget;
    tabs_->setDocumentMode(false);
    tabs_->setIconSize({22, 22});
    tabs_->addTab(downloads_, QIcon(":/icons/tab-home.png"), "Home");
    tabs_->addTab(new LibraryPage(library_), QIcon(":/icons/tab-library.png"), "Library");
    auto *settingsPage = new SettingsPage(downloads_, engine_, QSystemTrayIcon::isSystemTrayAvailable());
    tabs_->addTab(settingsPage, QIcon(":/icons/tab-settings.png"), "Settings");
    tabs_->addTab(new AboutPage, QIcon(":/icons/info.png"), "About");
    // The fish and the name, top right.
    auto *fish = new QLabel;
    fish->setPixmap(windowIcon().pixmap(26, 26));
    auto *wordmark = new QLabel("Queenfisher");
    wordmark->setObjectName("wordmark");
    auto *corner = new QWidget;
    auto *cornerLayout = new QHBoxLayout(corner);
    cornerLayout->setContentsMargins(0, 0, 0, 0);
    cornerLayout->setSpacing(1);   // the picture has its own clear margin
    cornerLayout->addWidget(fish);
    cornerLayout->addWidget(wordmark);
    tabs_->setCornerWidget(corner, Qt::TopRightCorner);
    setCentralWidget(tabs_);

    buildTray();
    buildMenus();
    buildStatusBar();
    connect(downloads_, &DownloadPage::activityChanged, this, &MainWindow::showActivity);
    connect(engine_, &Engine::readyChanged, this, &MainWindow::showEngine);
    connect(engine_, &Engine::statusChanged, this, &MainWindow::showEngine);
    showActivity(0, 0, 0);
    showEngine();

    // Queenfisher's own yt-dlp: installed on first run, updated once a day, repaired when a site changes.
    engine_->checkDaily();

    // A newer Queenfisher: a few seconds after start, then hourly while it runs (at most one check a day).
    appUpdate_ = new AppUpdate(QApplication::applicationVersion(), this);
    connect(appUpdate_, &AppUpdate::checked, this, &MainWindow::appUpdateChecked);
    connect(settingsPage, &SettingsPage::checkForAppUpdate, this, &MainWindow::checkForAppUpdate);
    const auto daily = [this] {
        if (AppSettings::get().updateCheck())
            appUpdate_->checkDaily();
    };
    QTimer::singleShot(5000, this, daily);
    auto *hourly = new QTimer(this);
    connect(hourly, &QTimer::timeout, this, daily);
    hourly->start(3600 * 1000);

    // Once the window is up: a popup for each missing tool, and for a failed fetch (once each).
    QTimer::singleShot(0, this, &MainWindow::checkTools);
    const auto failurePopup = [this](FetchedTool *tool, const QString &title, const QString &without) {
        auto shown = std::make_shared<bool>(false);
        connect(tool, &FetchedTool::readyChanged, this, [this, tool, title, without, shown] {
            if (!tool->busy() && !tool->lastError().isEmpty() && !std::exchange(*shown, true))
                askToContinue(title, tool->lastError() + ".\nQueenfisher will try again; " + without);
        });
    };
    failurePopup(ffmpeg_, "ffmpeg", "until then most downloads can't join picture and sound.");
    failurePopup(deno_, "Deno", "until then YouTube offers only low qualities.");
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    QSettings().setValue("window", saveGeometry());
    if (inTray() && !quitting_) {
        event->ignore();
        hide();
        return;
    }
    QMainWindow::closeEvent(event);
}

void MainWindow::checkTools()
{
#ifdef Q_OS_WIN
    const bool ownFfmpeg = true;   // fetched by Queenfisher itself
#else
    const bool ownFfmpeg = false;
#endif
    for (const MissingTool &tool : missingTools(ownFfmpeg))
        askToContinue(tool.name, tool.message);
    if (!ownFfmpeg)
        noteOldFfmpeg();
}

// The installed ffmpeg's version, asked in the background; an old one gets a log line and a
// status bar cell that stays, since the log is easy to miss.
void MainWindow::noteOldFfmpeg()
{
    const QString ffmpeg = QStandardPaths::findExecutable("ffmpeg");
    if (ffmpeg.isEmpty())
        return;
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p] {
        p->deleteLater();
        const QString version = oldFfmpegVersion(p->readAllStandardOutput());
        if (version.isEmpty())
            return;
        const QString note = "ffmpeg " + version + " is older than " + oldestFixedFfmpeg
                             + ": newer ones fix bugs in reading media files, updating it is safer";
        downloads_->log(note);
        ffmpegCell_->setText(QString("<span style='color:%1'>ffmpeg %2 is out of date</span>").arg(Theme::failed.name(), version));
        ffmpegCell_->setToolTip(note);
        ffmpegCell_->show();
    });
    connect(p, &QProcess::errorOccurred, p, &QObject::deleteLater);
    p->start(ffmpeg, {"-hide_banner", "-version"});
}

// OK carries on without it; Cancel closes Queenfisher.
void MainWindow::askToContinue(const QString &title, const QString &message)
{
    if (QMessageBox::warning(this, title + " is missing", message, QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Ok)
        == QMessageBox::Cancel)
        QTimer::singleShot(0, this, &MainWindow::quit);
}

void MainWindow::quit()
{
    quitting_ = true;
    QApplication::quit();
}

void MainWindow::buildMenus()
{
    QMenu *file = menuBar()->addMenu("&File");
    file->addAction(QIcon(":/icons/paste.png"), "&Paste Link", QKeySequence("Ctrl+Shift+V"), downloads_, &DownloadPage::pasteLink);
    file->addAction("&Choose Download Folder...", downloads_, &DownloadPage::chooseFolder);
    file->addAction(QIcon(":/icons/explore.png"), "&Open Downloads Directory", downloads_, &DownloadPage::openFolder);
    file->addSeparator();
    // Ctrl+Q everywhere (Cmd+Q on macOS): Qt's standard Quit key is empty on Windows.
    file->addAction("E&xit", QKeySequence(Qt::CTRL | Qt::Key_Q), this, &MainWindow::quit);

    QMenu *view = menuBar()->addMenu("&View");
    for (int i = 0; i < tabs_->count(); ++i)
        view->addAction("&" + tabs_->tabText(i), QKeySequence(QString("Ctrl+%1").arg(i + 1)), this,
                        [this, i] { tabs_->setCurrentIndex(i); });
    view->addSeparator();
    view->addAction(downloads_->logAction());
    view->addAction(toTray_);

    // The same settings as the Settings tab, ticked to match whenever the menu opens.
    AppSettings &s = AppSettings::get();
    QMenu *settings = menuBar()->addMenu("&Settings");
    settings->addAction(QIcon(":/icons/tab-settings.png"), "&Settings...", QKeySequence::Preferences, this,
                        [this] { tabs_->setCurrentIndex(settingsTab); });
    settings->addSeparator();
    QMenu *atOnce = settings->addMenu("&Downloads at Once");
    auto *atOnceGroup = new QActionGroup(atOnce);
    for (int n = 1; n <= AppSettings::maxAtOnce; ++n) {
        QAction *a = atOnce->addAction(QString::number(n), this, [this, n] { downloads_->setDownloadsAtOnce(n); });
        a->setCheckable(true);
        a->setData(n);
        atOnceGroup->addAction(a);
    }
    QAction *signIn = settings->addAction("Use Browser &Sign-in", &s, &AppSettings::setBrowserSignIn);
    signIn->setCheckable(true);
#ifdef Q_OS_MACOS
    QAction *keepInTray = settings->addAction("&Keep in Menu Bar", &s, &AppSettings::setKeepInTray);
#else
    QAction *keepInTray = settings->addAction("&Keep in Tray", &s, &AppSettings::setKeepInTray);
#endif
    keepInTray->setCheckable(true);
    keepInTray->setEnabled(tray_ != nullptr);
    settings->addSeparator();
    settings->addAction(QIcon(":/icons/retry.png"), "&Check for yt-dlp Updates", engine_, &YtDlpEngine::updateNow);
    QAction *nightly = settings->addAction("Use &Nightly yt-dlp", this, [this](bool on) {
        engine_->switchChannel(on ? YtDlpEngine::Nightly : YtDlpEngine::Stable);
    });
    nightly->setCheckable(true);
    connect(settings, &QMenu::aboutToShow, this, [this, atOnceGroup, signIn, keepInTray, nightly] {
        const AppSettings &s = AppSettings::get();
        for (QAction *a : atOnceGroup->actions())
            a->setChecked(a->data().toInt() == s.downloadsAtOnce());
        signIn->setChecked(s.browserSignIn());
        keepInTray->setChecked(s.keepInTray());
        nightly->setChecked(engine_->channel() == YtDlpEngine::Nightly);
        nightly->setEnabled(!engine_->busy());
    });

    QMenu *help = menuBar()->addMenu("&Help");
    help->addAction("Check for Queenfisher &Updates", this, &MainWindow::checkForAppUpdate);
    help->addSeparator();
    help->addAction("&About Queenfisher", this, [this] { tabs_->setCurrentIndex(tabs_->count() - 1); });
}

// Sunken cells left and right, like the status bars of the time.
void MainWindow::buildStatusBar()
{
    engineLight_ = new QLabel;
    engineLight_->setObjectName("cell");
    activity_ = new QLabel;
    activity_->setTextFormat(Qt::PlainText);   // status lines can quote network errors
    activity_->setObjectName("cell");
    engineCell_ = new QLabel;
    engineCell_->setTextFormat(Qt::PlainText);
    engineCell_->setObjectName("cell");

    statusBar()->setSizeGripEnabled(true);
    statusBar()->addWidget(engineLight_);
    statusBar()->addWidget(activity_);
    updateCell_ = new QLabel;
    updateCell_->setObjectName("cell");
    updateCell_->setOpenExternalLinks(true);
    updateCell_->hide();
    statusBar()->addPermanentWidget(updateCell_);
    ffmpegCell_ = new QLabel;
    ffmpegCell_->setObjectName("cell");
    ffmpegCell_->hide();
    statusBar()->addPermanentWidget(ffmpegCell_);
    statusBar()->addPermanentWidget(engineCell_);
}

void MainWindow::showActivity(int downloading, int waiting, double bytesPerSecond)
{
    QString text = QString("↓ %1 downloading").arg(downloading);
    if (bytesPerSecond > 0)
        text += QString(" @ %1 MB/s").arg(bytesPerSecond / 1e6, 0, 'f', 1);
    if (waiting)
        text += QString("  ·  %1 waiting").arg(waiting);
    activity_->setText(text);
    busy_ = downloading + waiting > 0;
    if (tray_)
        tray_->setToolTip("Queenfisher\n" + text);
}
#pragma endregion

#pragma region Tray and status
// Tray icon, only with Keep in Tray on: click it (on macOS its menu) to show or hide the
// window. Closing, View > Minimize to Tray and minimizing (not on Wayland) put the window there.
void MainWindow::buildTray()
{
    toTray_ = new QAction("Minimize to &Tray", this);
    toTray_->setShortcut(QKeySequence("Ctrl+M"));
    toTray_->setEnabled(false);
    connect(toTray_, &QAction::triggered, this, &QWidget::hide);
    if (!QSystemTrayIcon::isSystemTrayAvailable())
        return;   // nowhere to go: minimizing and closing work as usual
    tray_ = new QSystemTrayIcon(windowIcon(), this);
    auto *menu = new QMenu(this);
    showHide_ = menu->addAction("&Hide Queenfisher", this, &MainWindow::toggleWindow);
    connect(menu, &QMenu::aboutToShow, this, &MainWindow::updateShowHide);
    menu->addSeparator();
    menu->addAction("&Quit", this, &MainWindow::quit);
    tray_->setContextMenu(menu);
#ifndef Q_OS_MACOS   // a menu bar icon only opens its menu; toggling as well made Show hide the window again
    connect(tray_, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason why) {
        if (why == QSystemTrayIcon::Trigger)
            toggleWindow();
    });
#endif
    connect(&AppSettings::get(), &AppSettings::changed, this, &MainWindow::showTray);
    // Logging out or shutting down closes Queenfisher even when it's kept in the tray.
    connect(qApp, &QGuiApplication::commitDataRequest, this, [this] { quitting_ = true; });
    showTray();
}

void MainWindow::showTray()
{
    const bool on = AppSettings::get().keepInTray();
    tray_->setVisible(on);
    toTray_->setEnabled(on);
}

bool MainWindow::inTray() const { return tray_ && AppSettings::get().keepInTray(); }

// On screen, as far as Qt can tell: Wayland never reports a minimize, only that nothing shows,
// and X11 still counts a window on another desktop as shown (but not as the active one).
bool MainWindow::onScreen() const
{
    const bool shown = isVisible() && !isMinimized() && windowHandle() && windowHandle()->isExposed();
    return shown && (QGuiApplication::platformName() != "xcb" || isActiveWindow());
}

void MainWindow::toggleWindow()
{
    if (onScreen()) {
        hide();
        return;
    }
    showWindow();
}

void MainWindow::showWindow()
{
    if (isVisible() && !onScreen())
        hide();   // minimized or on another desktop: showing it again brings it here
    setWindowState(windowState() & ~Qt::WindowMinimized);   // keeps it maximized if it was
    show();
    raise();
    activateWindow();
}

void MainWindow::bringBack(const QByteArray &waylandToken, [[maybe_unused]] const QByteArray &startupId)
{
    const QString platform = QGuiApplication::platformName();
    // Wayland only lets a window take the front with the launcher's token; Qt reads it from here.
    if (!waylandToken.isEmpty() && platform.startsWith("wayland"))
        qputenv("XDG_ACTIVATION_TOKEN", waylandToken);
    showWindow();
#ifdef QUEENFISHER_X11
    if (platform == "xcb")
        X11Activation::bringToFront(windowHandle(), startupId);
#endif
    if (!busy_)
        return;
    tabs_->setCurrentWidget(downloads_);
    downloads_->notify("Queenfisher is already open, and its downloads are still running.");
}

void MainWindow::updateShowHide()
{
    if (showHide_)
        showHide_->setText(onScreen() ? "&Hide Queenfisher" : "&Show Queenfisher");
}

void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    updateShowHide();
}

void MainWindow::hideEvent(QHideEvent *event)
{
    QMainWindow::hideEvent(event);
    updateShowHide();
}

void MainWindow::changeEvent(QEvent *event)
{
    QMainWindow::changeEvent(event);
    if (event->type() != QEvent::WindowStateChange)
        return;
    updateShowHide();
    if (isMinimized() && inTray())
        QTimer::singleShot(0, this, &QWidget::hide);   // after the minimize finishes
}

void MainWindow::showEngine()
{
    const bool busy = engine_->busy();
    const bool ready = !engine_->version().isEmpty();
    const QString colour = busy ? Theme::busy.name() : ready ? Theme::accent.name() : Theme::failed.name();
    engineLight_->setText(QString("<span style='color:%1'>●</span> %2")
                              .arg(colour, busy ? "Updating" : ready ? "Ready" : "No yt-dlp"));
    engineCell_->setText(ready ? "yt-dlp " + engine_->version() : QString("yt-dlp not installed"));
}
#pragma endregion

#pragma region Queenfisher updates
void MainWindow::checkForAppUpdate()
{
    askedForUpdate_ = true;
    appUpdate_->checkNow();
}

void MainWindow::appUpdateChecked(bool ok)
{
    const bool asked = std::exchange(askedForUpdate_, false);
    const QString version = appUpdate_->newer();
    const bool skipped = !version.isEmpty() && version == AppSettings::get().skippedVersion();
    updateCell_->setText(QString("<a href='%1' style='color:%2'>Queenfisher %3 is out</a>")
                             .arg(AppUpdate::downloadPage, Theme::accent.name(), version));
    updateCell_->setVisible(!version.isEmpty() && !skipped);
    if (asked && !ok)
        QMessageBox::warning(this, "Queenfisher update", "Couldn't reach GitHub to check. Try again later.");
    else if (asked && version.isEmpty())
        QMessageBox::information(this, "Queenfisher update",
                                 "You have the newest Queenfisher (" + QApplication::applicationVersion() + ").");
    else if (!version.isEmpty() && (asked || !skipped))
        offerAppUpdate(version);
}

// Open Download Page, Remind Me Later or Skip This Version (quiet until the next one).
void MainWindow::offerAppUpdate(const QString &version)
{
    QMessageBox box(this);
    box.setWindowTitle("Queenfisher update");
    box.setIcon(QMessageBox::Information);
    box.setText(QString("Queenfisher %1 is out. You have %2.").arg(version, QApplication::applicationVersion()));
    box.setInformativeText("Get it from the download page. Your settings and Library stay as they are.");
    // One role for all three keeps them in this order on every platform.
    QPushButton *open = box.addButton("Open Download Page", QMessageBox::ActionRole);
    QPushButton *later = box.addButton("Remind Me Later", QMessageBox::ActionRole);
    QPushButton *skip = box.addButton("Skip This Version", QMessageBox::ActionRole);
    box.setDefaultButton(open);
    box.setEscapeButton(later);
    box.exec();
    if (box.clickedButton() == open) {
        QDesktopServices::openUrl(QUrl(AppUpdate::downloadPage));
    } else if (box.clickedButton() == skip) {
        AppSettings::get().setSkippedVersion(version);
        updateCell_->hide();
    }
}
#pragma endregion
