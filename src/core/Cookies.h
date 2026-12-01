#pragma once

#include <QByteArray>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QTemporaryFile>

class QSocketNotifier;

// Value for yt-dlp's --cookies-from-browser that matches the user's default browser,
// or empty when it can't be worked out. Firefox forks (Waterfox, LibreWolf, Floorp) aren't
// browsers yt-dlp knows by name, so they get "firefox:<profile folder>".
QString defaultBrowserCookies();

// The parts that don't depend on this computer, public for tests.
// browserId: what the system calls the default browser (Linux desktop file, Windows ProgId,
// macOS bundle id), matched without regard to case.
QString cookiesFor(const QString &browserId);
// The browser a defaultBrowserCookies() value reads, for messages: "Edge", "Waterfox",
// or "your browser" when it's none we know.
QString browserLabel(const QString &cookiesValue);
// macOS: the https handler's bundle id from LaunchServices' settings (as `plutil -convert
// json` prints them); "com.apple.safari" when nothing else was ever chosen.
QString launchServicesHttpsHandler(const QByteArray &json);

// Picks the profile from a Firefox-style profiles.ini: the one whose cookies were written
// most recently, so leftovers of an old install lose to the profile in use.
QString newestFirefoxProfile(const QString &profilesDir);

// The site a link belongs to, as sign-in is allowed for it: the host without "www.", short-link
// hosts as their full site (youtu.be is youtube.com). Empty for a public suffix (co.uk, github.io).
QString siteOf(const QString &url);

// The site name for display in the sign-in dialog: punycode when the host is an IDN, the
// original in brackets so legitimate non-ASCII domains stay readable. Empty input, empty output.
QString shownHost(const QString &site);

// Lines of a cookies.txt (Netscape format) for this site, its subdomains and the domains above
// it (youtube.com's for music.youtube.com); nothing for other sites.
QByteArray cookiesForSite(const QByteArray &cookiesTxt, const QString &site);

// Deletes sign-in files a killed or crashed Queenfisher left behind and says how many. Only call
// it while no export can be running (at startup, once this is the only Queenfisher).
int removeLeftoverCookies();

// Copies the default browser's cookies for one site into a file of its own, readable by this
// user only, so yt-dlp never holds the sign-ins of other sites. On Linux and macOS the browser's
// full set only passes through a pipe, never a file; on Windows (or where a pipe can't be used)
// it's a file that exists only from yt-dlp's exit until it's filtered, a moment later. The
// site's file is deleted with this object.
class CookieExport : public QObject
{
    Q_OBJECT

public:
    // ytDlp: the program that reads the browser; browser: a defaultBrowserCookies() value.
    CookieExport(QString ytDlp, QString browser, QString site, QObject *parent = nullptr);
    ~CookieExport() override;
    void start();
    QString file() const { return done_ ? mine_.fileName() : QString(); }   // empty until it worked

signals:
    void finished(bool ok, const QString &why);

private:
    void filter();
    void fail(const QString &why);
    bool openPipe(const QString &dir);   // Linux and macOS, not as root
    bool openFile(const QString &dir);   // otherwise
    QByteArray takeAll();
    void drain();                        // what yt-dlp wrote into the pipe so far
    void closeOwnWriter();
    void closePipe();
    void release();                      // this export is over: the folder can be listed again

    QString ytDlp_, browser_, site_;
    QProcess process_;
    QTemporaryFile mine_;
    QString allFile_;   // only where a pipe can't be used (Windows has none in its file system)
    QString pipe_;
    int readEnd_ = -1, ownWriter_ = -1;   // ownWriter_: no end of file before yt-dlp has written
    QSocketNotifier *notifier_ = nullptr;
    QByteArray got_;
    bool tooBig_ = false;
    bool done_ = false;
    bool counted_ = false;   // counted among the exports running
};
