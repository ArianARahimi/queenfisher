#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QStringList>

// Asks GitHub whether a newer Queenfisher is out. It only looks: nothing is downloaded or
// installed, the user gets a link to the download page instead. A release counts only when
// its SHA256SUMS carries a signature from a key built in here, so whoever controls the
// GitHub account still can't announce a release to installed copies.
class AppUpdate : public QObject
{
    Q_OBJECT

public:
    explicit AppUpdate(QString current, QObject *parent = nullptr);

    void checkDaily();   // at most once a day
    void checkNow();
    QString newer() const { return newer_; }   // version found, empty if none

    static inline const QString downloadPage = "https://composersoftware.net/projects/queenfisher.html";
    // Ed25519 public keys (hex) whose signature makes a release count; the private key never leaves the maintainer's computer.
    static inline const QStringList releaseKeys = {
        "0ecd6c3788c2a9eed33a29c97e5e88874f84e9e4ecbb3efdbd41adce7e648ce3",   // 2026-11-30
    };
    // "v0.2.0" against "0.1.0": the version without the v if it's newer, else empty. Public for tests.
    static QString newerVersion(const QString &tag, const QString &current);
    // sums is signed by one of keys and lists this version's files (so an old release's
    // signed file can't stand in for a new tag). Public for tests.
    static bool signedRelease(const QByteArray &sums, const QByteArray &signature, const QString &version, const QStringList &keys);

signals:
    void checked(bool ok);   // ok: GitHub answered; newer() says what it found

private:
    void checkSignature(const QString &version);
    void finish(bool ok, const QString &version);

    QString current_;
    QString newer_;
    bool busy_ = false;
    QNetworkAccessManager net_;
};
