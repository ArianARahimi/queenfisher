#include "Cookies.h"
#include "ChildProcess.h"
#include "ErrorRules.h"
#include "PrivateFolder.h"

#include <algorithm>
#include <utility>

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkCookie>
#include <QNetworkCookieJar>
#include <QProcess>
#include <QRandomGenerator>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

#ifdef Q_OS_WIN
#include <windows.h>   // before shlwapi.h, which needs its types

#include <shlwapi.h>
#else
#include <QSocketNotifier>

#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#pragma region Default browser
namespace {

// Where each Firefox-style browser keeps profiles.ini: Linux (from home), Windows (from
// %APPDATA%), macOS (from ~/Library/Application Support). Empty for browsers yt-dlp finds
// by itself.
struct Browser
{
    const char *match;
    const char *label;
    const char *ytDlpName;
    const char *onLinux, *onWindows, *onMac;
};
const Browser browsers[] = {
    {"waterfox", "Waterfox", "firefox", ".waterfox", "Waterfox", "Waterfox"},
    {"librewolf", "LibreWolf", "firefox", ".librewolf", "librewolf", "librewolf"},
    {"floorp", "Floorp", "firefox", ".floorp", "Floorp", "Floorp"},
    {"firefox", "Firefox", "firefox", ".mozilla/firefox", "Mozilla/Firefox", "Firefox"},
    {"brave", "Brave", "brave", "", "", ""},
    {"vivaldi", "Vivaldi", "vivaldi", "", "", ""},
    {"opera", "Opera", "opera", "", "", ""},
    {"edge", "Edge", "edge", "", "", ""},         // Windows MSEdgeHTM, macOS com.microsoft.edgemac
    {"chromium", "Chromium", "chromium", "", "", ""},
    {"chrome", "Chrome", "chrome", "", "", ""},      // Windows ChromeHTML, macOS com.google.chrome
    {"safari", "Safari", "safari", "", "", ""},
};

QString profilesDir(const Browser &b)
{
#ifdef Q_OS_WIN
    return *b.onWindows ? qEnvironmentVariable("APPDATA") + "/" + b.onWindows : QString();
#elif defined(Q_OS_MACOS)
    return *b.onMac ? QDir::homePath() + "/Library/Application Support/" + b.onMac : QString();
#else
    return *b.onLinux ? QDir::homePath() + "/" + b.onLinux : QString();
#endif
}

QString defaultBrowserId()
{
#ifdef Q_OS_WIN
    // Newer Windows 11 keeps the choice in UserChoiceLatest and leaves UserChoice stale, so ask the shell.
    wchar_t progId[256];
    DWORD size = sizeof progId / sizeof *progId;
    if (AssocQueryStringW(ASSOCF_NONE, ASSOCSTR_PROGID, L"https", L"open", progId, &size) == S_OK)
        return QString::fromWCharArray(progId);
    const QSettings choice(R"(HKEY_CURRENT_USER\Software\Microsoft\Windows\Shell\Associations\UrlAssociations\https\UserChoice)",
                           QSettings::NativeFormat);
    return choice.value("ProgId").toString();
#elif defined(Q_OS_MACOS)
    QProcess p;
    p.start("/usr/bin/plutil", {"-convert", "json", "-o", "-",
        QDir::homePath() + "/Library/Preferences/com.apple.LaunchServices/com.apple.launchservices.secure.plist"});
    return launchServicesHttpsHandler(p.waitForFinished(3000) && p.exitCode() == 0 ? p.readAllStandardOutput() : QByteArray());
#else
    QProcess p;
    p.start("xdg-mime", {"query", "default", "x-scheme-handler/https"});
    return p.waitForFinished(3000) ? QString::fromUtf8(p.readAllStandardOutput()).trimmed() : QString();
#endif
}

}

QString launchServicesHttpsHandler(const QByteArray &json)
{
    const QJsonArray handlers = QJsonDocument::fromJson(json).object().value("LSHandlers").toArray();
    for (const auto &h : handlers) {
        const QJsonObject o = h.toObject();
        if (o.value("LSHandlerURLScheme").toString() == "https" && !o.value("LSHandlerRoleAll").toString().isEmpty())
            return o.value("LSHandlerRoleAll").toString();
    }
    return "com.apple.safari";   // never changed: Safari is the default
}

QString newestFirefoxProfile(const QString &profilesDir)
{
    QSettings ini(profilesDir + "/profiles.ini", QSettings::IniFormat);
    QString best;
    QDateTime newest;
    for (const QString &group : ini.childGroups()) {
        if (!group.startsWith("Profile"))
            continue;
        ini.beginGroup(group);
        const QString path = ini.value("Path").toString();
        const bool relative = ini.value("IsRelative", 1).toInt() == 1;
        ini.endGroup();
        if (path.isEmpty())
            continue;
        const QString dir = relative ? profilesDir + "/" + path : path;
        const QFileInfo cookies(dir + "/cookies.sqlite");
        if (cookies.exists() && (best.isEmpty() || cookies.lastModified() > newest)) {
            best = QDir::cleanPath(dir);
            newest = cookies.lastModified();
        }
    }
    return best;
}

QString cookiesFor(const QString &browserId)
{
    const QString id = browserId.toLower();
    if (id.isEmpty())
        return {};
    for (const Browser &b : browsers) {
        if (!id.contains(b.match))
            continue;
        const QString dir = profilesDir(b);
        if (dir.isEmpty())
            return b.ytDlpName;
        const QString profile = newestFirefoxProfile(dir);
        return profile.isEmpty() ? QString() : QString("%1:%2").arg(b.ytDlpName, profile);
    }
    return {};
}

QString browserLabel(const QString &cookiesValue)
{
    const QString value = cookiesValue.toLower();
    for (const Browser &b : browsers)
        if (value.contains(b.match))   // "firefox:<path>" names a fork by its folder
            return b.label;
    return "your browser";
}

QString defaultBrowserCookies()
{
    return cookiesFor(defaultBrowserId());
}
#pragma endregion

#pragma region Cookies for one site
namespace {
// Qt's cookie jar refuses cookies set on a public suffix (com, co.uk, github.io); ask it.
class SuffixCheck : public QNetworkCookieJar
{
public:
    static bool isPublicSuffix(const QString &host)
    {
        QNetworkCookie probe;
        probe.setDomain("." + host);
        return !SuffixCheck().validateCookie(probe, QUrl("https://x." + host));
    }
};
}

QString siteOf(const QString &url)
{
    // Short-link hosts whose sign-in lives on the full site.
    static const QHash<QString, QString> shortHosts = {
        {"youtu.be", "youtube.com"}, {"redd.it", "reddit.com"}, {"fb.watch", "facebook.com"}};
    QString host = QUrl(url.trimmed()).host().toLower();
    if (host.startsWith("www."))
        host = host.mid(4);
    host = shortHosts.value(host, host);
    return host.isEmpty() || SuffixCheck::isPublicSuffix(host) ? QString() : host;
}

QString shownHost(const QString &site)
{
    const QString ace = QString::fromUtf8(QUrl::toAce(site));
    return ace.isEmpty() || ace == site ? site : ace + " (" + site + ")";
}

QByteArray cookiesForSite(const QByteArray &cookiesTxt, const QString &site)
{
    const QString wanted = site.toLower();
    QByteArray out = "# Netscape HTTP Cookie File\n";
    if (wanted.isEmpty() || SuffixCheck::isPublicSuffix(wanted))
        return out;
    for (QByteArray line : cookiesTxt.split('\n')) {
        line.replace('\r', "");
        const bool httpOnly = line.startsWith("#HttpOnly_");   // a cookie line, not a comment
        const qsizetype tab = line.indexOf('\t');
        if (tab < 0 || (line.startsWith('#') && !httpOnly))
            continue;
        QString domain = QString::fromUtf8(line.left(tab)).toLower().mid(httpOnly ? 10 : 0);
        if (domain.startsWith('.'))
            domain = domain.mid(1);
        // Exact match always; subdomain rules only when both have a dot, so a bare TLD
        // (wanted = "com") does not match every .com cookie.
        if (domain == wanted
            || (domain.contains('.') && wanted.contains('.') && (domain.endsWith("." + wanted) || wanted.endsWith("." + domain))))
            out += line + "\n";
    }
    return out;
}

namespace {
QString cookieFolder() { return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/cookies"; }

QString randomName(const char *prefix, const char *ext)
{
    return prefix + QString::number(QRandomGenerator::system()->generate64(), 16) + ext;
}

int exporting = 0;   // exports running, all on the window's thread

// While an export runs, on Linux and macOS, the folder's names can't be listed (nor watched, on
// Linux), only opened by whoever knows them: the random names of the pipe and files stay
// Queenfisher's. Otherwise it's an ordinary private folder, so deleting the cache still works.
bool cookieFolderReady(bool hidden)
{
    const QString dir = cookieFolder();
#ifdef Q_OS_WIN
    Q_UNUSED(hidden)
    return makePrivateFolder(dir);
#else
    return (QFileInfo::exists(dir) || makePrivateFolder(dir))
           && ::chmod(QFile::encodeName(dir).constData(), S_IWUSR | S_IXUSR | (hidden ? 0 : S_IRUSR)) == 0;
#endif
}
}

int removeLeftoverCookies()
{
    if (!QFileInfo::exists(cookieFolder()) || !cookieFolderReady(false))
        return 0;
    QDir dir(cookieFolder());
    int removed = 0;
    for (const QString &name : dir.entryList({"all-*.txt", "all-*.pipe", "site-*.txt"}, QDir::Files | QDir::Hidden | QDir::System))
        removed += dir.remove(name) ? 1 : 0;
    return removed;
}

CookieExport::CookieExport(QString ytDlp, QString browser, QString site, QObject *parent)
    : QObject(parent), ytDlp_(std::move(ytDlp)), browser_(std::move(browser)), site_(std::move(site))
{
    ChildProcess::ownGroup(process_);
    connect(&process_, &QProcess::finished, this, &CookieExport::filter);   // exits 2: no link given
    connect(&process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            fail("Couldn't start yt-dlp to read your browser's sign-in");
    });
}

CookieExport::~CookieExport()
{
    disconnect(&process_, nullptr, this, nullptr);
    ChildProcess::stopAndWait(process_);
    closePipe();
    release();
}

void CookieExport::release()
{
    if (std::exchange(counted_, false) && --exporting == 0)
        cookieFolderReady(false);
}

// yt-dlp reads the browser and saves what it read with --cookies, even without a link.
void CookieExport::start()
{
    const QString dir = cookieFolder();
    mine_.setFileTemplate(dir + "/site-XXXXXX.txt");
    counted_ = true;
    ++exporting;
    if (!cookieFolderReady(true) || !(openPipe(dir) || openFile(dir)))
        return fail("Couldn't make a private place for the sign-in");
    process_.start(ytDlp_,
        {"--ignore-config", "--no-plugin-dirs", "--cookies-from-browser", browser_, "--cookies", pipe_.isEmpty() ? allFile_ : pipe_});
    QTimer::singleShot(60000, this, [this] { ChildProcess::stop(process_, true); });
}

// Windows, or where a pipe can't be used: only a name. yt-dlp makes the file as it exits, after
// reading the browser, and it's read and deleted right then; nothing is there meanwhile.
bool CookieExport::openFile(const QString &dir)
{
    allFile_ = dir + "/" + randomName("all-", ".txt");
    return !QFile::exists(allFile_);
}

// What yt-dlp saved, every site's; its pipe or file is gone afterwards.
QByteArray CookieExport::takeAll()
{
    QByteArray all;
    if (!pipe_.isEmpty()) {
        closeOwnWriter();   // yt-dlp has exited: the rest ends in end of file
        drain();
        all = std::exchange(got_, {});
    } else if (QFile file(allFile_); file.open(QIODevice::ReadOnly)) {
        all = file.readAll();
    }
    closePipe();
    if (!allFile_.isEmpty())
        QFile::remove(allFile_);
    return all;
}

#ifdef Q_OS_WIN
bool CookieExport::openPipe(const QString &) { return false; }
void CookieExport::drain() { }
void CookieExport::closeOwnWriter() { }
void CookieExport::closePipe() { }
#else
// A pipe yt-dlp can only write into: it skips reading a cookies file it can't read and just saves.
// Not as root, which reads it anyway and would wait on it forever.
bool CookieExport::openPipe(const QString &dir)
{
    if (geteuid() == 0)
        return false;
    for (int tries = 0; tries < 5 && pipe_.isEmpty(); ++tries) {
        const QString path = dir + "/" + randomName("all-", ".pipe");
        if (mkfifo(QFile::encodeName(path).constData(), S_IRUSR | S_IWUSR) == 0)
            pipe_ = path;
        else if (errno != EEXIST)
            return false;   // a file system without pipes
    }
    if (pipe_.isEmpty())
        return false;
    const QByteArray name = QFile::encodeName(pipe_);
    readEnd_ = ::open(name.constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    ownWriter_ = ::open(name.constData(), O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    if (readEnd_ < 0 || ownWriter_ < 0 || chmod(name.constData(), S_IWUSR) != 0) {
        closePipe();
        return false;
    }
    notifier_ = new QSocketNotifier(readEnd_, QSocketNotifier::Read, this);
    connect(notifier_, &QSocketNotifier::activated, this, &CookieExport::drain);
    return true;
}

void CookieExport::drain()
{
    constexpr qsizetype limit = 64 << 20;   // far more than any browser's cookies
    char buffer[16384];
    while (readEnd_ >= 0) {
        const ssize_t n = ::read(readEnd_, buffer, sizeof buffer);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return;   // all read for now (EAGAIN), or yt-dlp is done (0)
        got_.append(buffer, n);
        if (got_.size() > limit) {   // nothing more is read: a cut-off rest must not pass for the whole
            tooBig_ = true;
            closePipe();
            ChildProcess::stop(process_, true);
        }
    }
}

void CookieExport::closeOwnWriter()
{
    if (ownWriter_ >= 0)
        ::close(std::exchange(ownWriter_, -1));
}

void CookieExport::closePipe()
{
    delete std::exchange(notifier_, nullptr);
    closeOwnWriter();
    if (readEnd_ >= 0)
        ::close(std::exchange(readEnd_, -1));
    if (!pipe_.isEmpty())
        QFile::remove(std::exchange(pipe_, {}));
    got_.clear();
}
#endif

void CookieExport::filter()
{
    const QStringList problems = problemLines(process_.readAllStandardError());
    const Diagnosis d = diagnose(problems);
    const bool errored = std::any_of(problems.cbegin(), problems.cend(), [](const QString &l) { return l.startsWith("ERROR:"); });
    const QByteArray all = takeAll();   // every site's sign-ins: gone as soon as this site's are out
    if (tooBig_)
        return fail("Your browser's sign-ins were too much to read");
    const QByteArray mine = cookiesForSite(all, site_);
    if (mine.count('\n') < 2) {
        const QString browser = browserLabel(browser_);
        if (d.problem == Problem::PrivateCookies)
            return fail(d.message);
        if (d.problem == Problem::BrowserCookies)
            return fail(QString("Couldn't read %1's sign-in. Close %1 and retry").arg(browser));
        if (errored)
            return fail(QString("Couldn't read %1's sign-in: %2").arg(browser, d.message));
        return fail("Your browser has no sign-in for " + site_);
    }
    if (!mine_.open() || mine_.write(mine) != mine.size())
        return fail("Couldn't save the sign-in for " + site_);
    mine_.close();
    done_ = true;
    release();
    emit finished(true, {});
}

void CookieExport::fail(const QString &why)
{
    closePipe();
    if (!allFile_.isEmpty())
        QFile::remove(allFile_);
    release();
    emit finished(false, why);
}
#pragma endregion
