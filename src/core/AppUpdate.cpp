#include "AppUpdate.h"
#include "YtDlpEngine.h"

#include <QDateTime>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSettings>

#include <openssl/evp.h>

#include <memory>

namespace {
constexpr qint64 maxSums = 64 * 1024, maxSignature = 1024;   // both are a few hundred bytes

QNetworkRequest request(const QUrl &url)
{
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, "Queenfisher");
    req.setTransferTimeout(30000);
    return req;
}

// By status, not error: a big "not found" page is cut off by the size limit first.
bool notFound(const QNetworkReply *reply) { return reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 404; }

bool ed25519Verify(const QByteArray &publicKey, const QByteArray &message, const QByteArray &signature)
{
    const auto bytes = [](const QByteArray &b) { return reinterpret_cast<const unsigned char *>(b.constData()); };
    std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key(
        EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, nullptr, bytes(publicKey), publicKey.size()), EVP_PKEY_free);
    std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    return key && ctx && EVP_DigestVerifyInit(ctx.get(), nullptr, nullptr, nullptr, key.get()) == 1
           && EVP_DigestVerify(ctx.get(), bytes(signature), signature.size(), bytes(message), message.size()) == 1;
}
}

AppUpdate::AppUpdate(QString current, QObject *parent) : QObject(parent), current_(std::move(current)) {}

QString AppUpdate::newerVersion(const QString &tag, const QString &current)
{
    static const QRegularExpression valid(R"(^v?(\d+\.\d+\.\d+)$)");
    const QRegularExpressionMatch m = valid.match(tag);
    if (!m.hasMatch())
        return {};
    const QString version = m.captured(1);
    return YtDlpEngine::compareVersions(version, current) > 0 ? version : QString();
}

bool AppUpdate::signedRelease(const QByteArray &sums, const QByteArray &signature, const QString &version, const QStringList &keys)
{
    if (signature.size() != 64 || !sums.contains("  Queenfisher-" + version.toLatin1() + "-"))
        return false;
    for (const QString &hex : keys)
        if (ed25519Verify(QByteArray::fromHex(hex.toLatin1()), sums, signature))
            return true;
    return false;
}

void AppUpdate::checkDaily()
{
    const qint64 last = QSettings().value("appUpdateChecked").toLongLong();
    if (QDateTime::currentMSecsSinceEpoch() - last >= 24 * 3600 * 1000LL)
        checkNow();
}

void AppUpdate::checkNow()
{
    if (busy_)
        return;
    busy_ = true;
    // /releases/latest redirects to /releases/tag/<tag>, like the yt-dlp check.
    QNetworkRequest req = request(QUrl("https://github.com/ArianARahimi/queenfisher/releases/latest"));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    QNetworkReply *reply = net_.head(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        const QString target = reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl().path();
        if (!target.contains("/releases/tag/"))
            return finish(false, {});
        const QString version = newerVersion(target.section('/', -1), current_);
        if (version.isEmpty())
            return finish(true, {});
        checkSignature(version);
    });
}

// The release's SHA256SUMS, then its signature: only a signed release is announced.
void AppUpdate::checkSignature(const QString &version)
{
    const QString base = "https://github.com/ArianARahimi/queenfisher/releases/download/v" + version + "/";
    const auto get = [this](const QString &url, qint64 limit) {
        QNetworkReply *reply = net_.get(request(QUrl(url)));   // GitHub redirects to its file host
        connect(reply, &QNetworkReply::downloadProgress, reply, [reply, limit](qint64 got, qint64 total) {
            if (got > limit || total > limit)
                reply->abort();
        });
        return reply;
    };
    QNetworkReply *sums = get(base + "SHA256SUMS", maxSums);
    connect(sums, &QNetworkReply::finished, this, [this, sums, get, base, version] {
        sums->deleteLater();
        if (sums->error())
            return finish(notFound(sums), {});   // not found: an unsigned release
        QNetworkReply *sig = get(base + "SHA256SUMS.sig", maxSignature);
        connect(sig, &QNetworkReply::finished, this, [this, sig, version, text = sums->readAll()] {
            sig->deleteLater();
            if (sig->error())
                return finish(notFound(sig), {});
            finish(true, signedRelease(text, sig->readAll(), version, releaseKeys) ? version : QString());
        });
    });
}

void AppUpdate::finish(bool ok, const QString &version)
{
    busy_ = false;
    if (ok) {
        QSettings().setValue("appUpdateChecked", QDateTime::currentMSecsSinceEpoch());
        newer_ = version;
    }
    emit checked(ok);
}
