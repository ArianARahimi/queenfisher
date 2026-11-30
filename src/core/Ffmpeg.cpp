#include "Ffmpeg.h"

#include <QDir>

Ffmpeg::Ffmpeg(const QString &dataDir, QObject *parent) : FetchedTool(dataDir + "/ffmpeg", "ffmpeg", "about 200 MB", parent) { }

bool Ffmpeg::wanted() const
{
#ifdef Q_OS_WIN
    return true;
#else
    return false;   // installed with the system's package manager
#endif
}

bool Ffmpeg::source(Source *s) const
{
    // A month-end build: yt-dlp keeps those for years, daily ones only for about two weeks.
    // Static: Windows may block unsigned DLLs loaded beside an exe (seen with Smart App Control).
    s->zip = QUrl("https://github.com/yt-dlp/FFmpeg-Builds/releases/download/autobuild-2026-10-31-18-18/"
                  "ffmpeg-N-128251-g6d1bfd7609-win64-gpl.zip");
    s->sha256 = "7c3535fd0e0960bbebb8bf8acc71292e855c97f58a628fd4f43aacc2adc16c87";
    s->limit = 400LL << 20;   // the zip is about 200 MB
    return true;
}

// Only the two programs, from the bin folder; nothing else is kept.
bool Ffmpeg::keep(const QFileInfo &f) const
{
    const QString name = f.fileName();
    return (name == exe("ffmpeg") || name == exe("ffprobe")) && f.absoluteDir().dirName() == "bin";
}
