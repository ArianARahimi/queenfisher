#pragma once

#include <QList>
#include <QString>

class QNetworkReply;

// Programs yt-dlp leans on that Queenfisher doesn't bring: ffmpeg on Linux and macOS (joins
// picture and sound, converts). Deno, and ffmpeg on Windows, Queenfisher fetches itself.
// Each missing one comes with a short message for a popup.
struct MissingTool
{
    QString name;
    QString message;
};

// ownFfmpeg: Queenfisher has (or will fetch) its own ffmpeg, as on Windows.
QList<MissingTool> missingTools(bool ownFfmpeg);

// ffmpeg reads files from any site, so an old one is worth pointing out.
inline constexpr const char *oldestFixedFfmpeg = "5.1";   // ffmpeg's oldest line still getting fixes

// A failed fetch from GitHub in plain words: the HTTP status when there is one (Qt's text then
// holds only the long signed link), else Qt's own error text.
QString downloadError(int httpStatus, const QString &errorString);
QString downloadError(const QNetworkReply *reply);

// From "ffmpeg -version" output: its version if older than oldestFixedFfmpeg, else empty
// (also when unknown, as for git builds).
QString oldFfmpegVersion(const QByteArray &versionOutput);
