// Queenfisher - free media downloader. GPL-3.0-or-later.
#include "core/PrivateFolder.h"
#include "core/SingleInstance.h"
#include "ui/MainWindow.h"
#include "ui/Theme.h"

#include <QApplication>
#include <QFileInfo>
#include <QNetworkProxyFactory>
#include <QSettings>
#include <QSslCertificate>
#include <QSslConfiguration>
#include <QStandardPaths>
#include <QStringList>

#include <cstdio>
#include <cstring>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {

// "--version" or "-v": print it and quit, before any window system is needed (works over SSH).
bool printVersion(int argc, char *argv[])
{
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--version") != 0 && std::strcmp(argv[i], "-v") != 0)
            continue;
#ifdef Q_OS_WIN
        // A window program has no console: use the one it was started from, unless output is redirected.
        const HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
        if ((out == nullptr || out == INVALID_HANDLE_VALUE) && AttachConsole(ATTACH_PARENT_PROCESS))
            std::freopen("CONOUT$", "w", stdout);
#endif
        std::puts("Queenfisher " QUEENFISHER_VERSION);
        return true;
    }
    return false;
}

// Apps opened from the Dock or Finder get only /usr/bin:/bin:/usr/sbin:/sbin, so ffmpeg from
// Homebrew (/opt/homebrew/bin, /usr/local/bin on Intel) or MacPorts would never be found, by
// Queenfisher or by yt-dlp. They're added once, here, for both.
void addPackageManagerPaths()
{
#ifdef Q_OS_MACOS
    QStringList path = qEnvironmentVariable("PATH").split(':', Qt::SkipEmptyParts);
    for (const char *dir : {"/opt/homebrew/bin", "/usr/local/bin", "/opt/local/bin"})
        if (!path.contains(dir))
            path << dir;
    qputenv("PATH", path.join(':').toUtf8());
#endif
}

// The AppImage carries Ubuntu's OpenSSL, which can't use every system's certificate store
// (on Fedora each download failed its certificate check). Give Qt the system's own list of
// root certificates instead, from the first bundle file there is.
void useSystemCertificates()
{
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
    if (!qEnvironmentVariableIsSet("APPIMAGE"))
        return;
    // Debian, Ubuntu and Arch; Fedora and RHEL; openSUSE; Alpine and others.
    for (const char *file : {"/etc/ssl/certs/ca-certificates.crt", "/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem",
             "/etc/ssl/ca-bundle.pem", "/etc/ssl/cert.pem"}) {
        const QList<QSslCertificate> roots = QSslCertificate::fromPath(QString::fromLatin1(file));
        if (roots.isEmpty())
            continue;
        QSslConfiguration config = QSslConfiguration::defaultConfiguration();
        config.setCaCertificates(roots);
        QSslConfiguration::setDefaultConfiguration(config);
        return;
    }
#endif
}

// History, partial downloads and settings (sign-in sites) for this user's eyes only.
void keepFoldersPrivate()
{
    makePrivateFolder(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
    makePrivateFolder(QStandardPaths::writableLocation(QStandardPaths::CacheLocation));
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)   // macOS keeps settings in its own private Preferences
    makePrivateFolder(QFileInfo(QSettings().fileName()).absolutePath());
#endif
}
}

int main(int argc, char *argv[])
{
    if (printVersion(argc, argv))
        return 0;
    addPackageManagerPaths();
    const LaunchTokens tokens = LaunchTokens::fromEnvironment();
    QApplication app(argc, argv);
    QApplication::setApplicationName("Queenfisher");
    QApplication::setOrganizationName("Queenfisher");
    QApplication::setApplicationVersion(QUEENFISHER_VERSION);
    keepFoldersPrivate();
    useSystemCertificates();

    SingleInstance instance(SingleInstance::defaultName(), tokens);
    if (instance.alreadyRunning())
        return 0;   // the open Queenfisher shows its window instead

    QNetworkProxyFactory::setUseSystemConfiguration(true);   // honour the system or environment proxy
    Theme::apply(app);

    MainWindow window;
    QObject::connect(&instance, &SingleInstance::showRequested, &window, &MainWindow::bringBack);
    window.show();
    return QApplication::exec();
}
