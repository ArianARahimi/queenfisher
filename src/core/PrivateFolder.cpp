#include "PrivateFolder.h"

#include <QDir>
#include <QFile>

#ifndef Q_OS_WIN
#include <sys/stat.h>
#endif

bool makePrivateFolder(const QString &dir)
{
#ifdef Q_OS_WIN
    return QDir().mkpath(dir);
#else
    const QString path = QFileInfo(dir).absoluteFilePath();
    // A new leaf is created 0700, not mkpath's 0755, so it is never readable by other users.
    if (QFile::exists(path))
        return QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    const QString parent = QFileInfo(path).absolutePath();
    if (parent.isEmpty() || !QDir().mkpath(parent))
        return false;
    return ::mkdir(path.toUtf8().constData(), 0700) == 0 || QFile::exists(path);
#endif
}
