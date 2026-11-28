#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>

#include <atomic>

// Finished downloads, remembered between runs in a small JSON file.
class Library : public QObject
{
    Q_OBJECT

public:
    struct Entry
    {
        QString title, url, file, format;
        qint64 bytes = 0;
        QDateTime finished;
    };

    explicit Library(QString file, QObject *parent = nullptr);
    const QList<Entry> &entries() const { return entries_; }   // newest first
    void add(const Entry &entry);
    void remove(int index);
    void forgetMissing();   // drops entries whose file was moved or deleted
    bool scanning() const { return scanning_; }   // true while the missing-file scan is in

signals:
    void changed();

private:
    void load();
    void save() const;

    QString file_;
    QList<Entry> entries_;
    std::atomic<bool> scanning_ = false;   // a missing-file scan is in progress
    int scanRun_ = 0;   // overlapping scans: only the newest gets the say
};
