/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QtGlobal>

namespace qnemu
{

struct RomArchiveEntry
{
    QString name;
    QByteArray data;
};

/**
 * Reads a single ROM out of an archive.
 *
 * libarchive handles the container and compression method, so zip/7z/rar all
 * go through the same path.  Archives with zero or multiple matching entries
 * are rejected instead of guessing which file the user meant.
 */
class RomArchive
{
public:
    /// ROM images are at most a few MiB; leave room for unusual dumps.
    static constexpr qint64 MaxRomSize = 16 * 1024 * 1024;

    static bool isArchivePath(const QString& path);

    /// Uses the built-in Game Boy extensions (gb/gbc/sgb).
    static bool read(const QString& path, RomArchiveEntry* entry,
        QString* error = nullptr);

    /// Reads the single regular entry whose lowercase extension (without dot)
    /// is in `extensions`.  Platform inspectors supply their own list.
    static bool read(const QString& path, RomArchiveEntry* entry, QString* error,
        const QStringList& extensions);
};

}  // namespace qnemu
