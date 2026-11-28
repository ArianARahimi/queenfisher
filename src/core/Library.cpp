#include "Library.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

namespace {
constexpr int keep = 1000;   // oldest entries drop off after this many
}

Library::Library(QString file, QObject *parent) : QObject(parent), file_(std::move(file))
{
    load();
    forgetMissing();
}

Library::~Library()
{
    if (scanner_.joinable())
        scanner_.join();
}

void Library::forgetMissing()
{
    settle();   // one check at a time; the one running may predate a deletion
    QStringList files;
    for (const Entry &e : entries_)
        files.append(e.file);
    missing_.clear();
    scanner_ = std::thread([this, files] {
        for (const QString &f : files)
            if (!QFileInfo::exists(f))
                missing_.insert(f);
        QMetaObject::invokeMethod(this, &Library::settle, Qt::QueuedConnection);
    });
}

void Library::settle()
{
    if (!scanner_.joinable())
        return;
    scanner_.join();
    // Checked again here: a file can come back (downloaded again) while the check ran.
    if (entries_.removeIf([this](const Entry &e) { return missing_.contains(e.file) && !QFileInfo::exists(e.file); }) > 0) {
        save();
        emit changed();
    }
}

void Library::add(const Entry &entry)
{
    entries_.removeIf([&](const Entry &e) { return e.file == entry.file; });   // one row per file, newest on top
    entries_.prepend(entry);
    while (entries_.size() > keep)
        entries_.removeLast();
    save();
    emit changed();
}

void Library::remove(int index)
{
    if (index < 0 || index >= entries_.size())
        return;
    entries_.removeAt(index);   // only forgets it; the file stays where it is
    save();
    emit changed();
}

void Library::load()
{
    QFile f(file_);
    if (!f.open(QIODevice::ReadOnly))
        return;
    for (const auto &v : QJsonDocument::fromJson(f.readAll()).array()) {
        const QJsonObject o = v.toObject();
        entries_.append({o["title"].toString(), o["url"].toString(), o["file"].toString(), o["format"].toString(),
                         qint64(o["bytes"].toDouble()), QDateTime::fromString(o["finished"].toString(), Qt::ISODate)});
    }
}

// QSaveFile writes to a temporary file first, so a crash can't leave half a library.
void Library::save() const
{
    QDir().mkpath(QFileInfo(file_).absolutePath());
    QJsonArray list;
    for (const Entry &e : entries_)
        list.append(QJsonObject{{"title", e.title}, {"url", e.url}, {"file", e.file}, {"format", e.format},
                                {"bytes", double(e.bytes)}, {"finished", e.finished.toString(Qt::ISODate)}});
    QSaveFile f(file_);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(list).toJson(QJsonDocument::Compact));
        f.commit();
    }
}
