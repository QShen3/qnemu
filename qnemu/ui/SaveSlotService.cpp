/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/ui/SaveSlotService.h"

#include <utility>

#include <QtCore/QCoreApplication>
#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QVariantMap>

#include "qnemu/ui/AppSettings.h"
#include "qnemu/ui/SavePaths.h"

namespace qnemu
{

SaveSlotService::SaveSlotService(AppSettings& settingsValue) :
    settings(settingsValue)
{
}

void SaveSlotService::setBlockedReasonProvider(
    std::function<QString(const QString&)> provider)
{
    blockedReasonProvider = std::move(provider);
}

QString SaveSlotService::translate(const char* text)
{
    return QCoreApplication::translate("AppController", text);
}

QString SaveSlotService::saveDataBlockedReason(const QString& romPath) const
{
    return blockedReasonProvider ? blockedReasonProvider(romPath) : QString();
}

bool SaveSlotService::saveDataEditable(const QString& romPath) const
{
    return saveDataBlockedReason(romPath).isEmpty();
}

QString SaveSlotService::saveDirectoryForSlot(int slot) const
{
    if (slot <= 0) {
        return settings.savePath();
    }
    return QDir(settings.savePath()).filePath(
        QStringLiteral("link%1").arg(slot));
}

QString SaveSlotService::linkSavePath(const QString& romPath, int slot) const
{
    if (slot < 0 || slot >= saveSlotCount) {
        return {};
    }
    return savePathForRom(saveDirectoryForSlot(slot), romPath);
}

QString SaveSlotService::rtcFilePathForSlot(const QString& romPath, int slot) const
{
    if (slot < 0 || slot >= saveSlotCount) {
        return {};
    }
    return rtcPathForRom(saveDirectoryForSlot(slot), romPath);
}

QString SaveSlotService::saveSlotLabel(const QString& romPath, int slot) const
{
    const QString customName =
        settings.saveSlotName(saveFileStem(romPath), slot);
    return customName.isEmpty() ? defaultSaveSlotLabel(slot) : customName;
}

QString SaveSlotService::defaultSaveSlotLabel(int slot) const
{
    switch (slot) {
    case 0:
        return translate("Game save");
    case 1:
        return translate("Link save 1");
    case 2:
        return translate("Link save 2");
    default:
        return translate("Link save 3");
    }
}

QVariantList SaveSlotService::saveSlots(const QString& romPath) const
{
    QVariantList options;
    for (int slot = 0; slot < saveSlotCount; ++slot) {
        const QString path = linkSavePath(romPath, slot);
        const QString rtcPath = rtcFilePathForSlot(romPath, slot);
        const QFileInfo info(path);
        const QFileInfo rtcInfo(rtcPath);
        QVariantMap option;
        option.insert(QStringLiteral("slot"), slot);
        option.insert(QStringLiteral("label"), saveSlotLabel(romPath, slot));
        option.insert(QStringLiteral("path"), path);
        option.insert(QStringLiteral("exists"), info.exists());
        option.insert(QStringLiteral("size"), info.exists() ? info.size() : 0);
        option.insert(QStringLiteral("modified"),
            info.exists() ? info.lastModified().toString(Qt::ISODate) : QString());
        option.insert(QStringLiteral("rtcPath"), rtcPath);
        option.insert(QStringLiteral("rtcExists"), rtcInfo.exists());
        options.append(option);
    }
    return options;
}

QVariantList SaveSlotService::saveBackups(const QString& romPath) const
{
    QVariantList list;
    const QVector<SaveBackup> backups =
        findSaveBackups(settings.savePath(), romPath);
    for (const SaveBackup& backup : backups) {
        const QFileInfo info(backup.path);
        QVariantMap entry;
        entry.insert(QStringLiteral("slot"), backup.slot);
        entry.insert(QStringLiteral("slotLabel"),
            saveSlotLabel(romPath, backup.slot));
        entry.insert(QStringLiteral("path"), backup.path);
        entry.insert(QStringLiteral("rtcPath"), backup.rtcPath);
        entry.insert(QStringLiteral("fileName"), info.fileName());
        entry.insert(QStringLiteral("size"), info.size());
        entry.insert(QStringLiteral("timestamp"),
            backup.timestamp.toString(Qt::ISODate));
        list.append(entry);
    }
    return list;
}

SaveSlotResult SaveSlotService::renameSaveSlot(const QString& romPath, int slot,
    const QString& name)
{
    if (romPath.isEmpty() || slot < 0 || slot >= saveSlotCount) {
        return {};
    }
    const QString trimmed = name.trimmed();
    settings.setSaveSlotName(saveFileStem(romPath), slot, trimmed);
    if (trimmed.isEmpty()) {
        return {true, translate("Reset save name to %1")
                          .arg(defaultSaveSlotLabel(slot))};
    }
    return {true, translate("Renamed %1 to %2")
                      .arg(defaultSaveSlotLabel(slot), trimmed)};
}

SaveSlotResult SaveSlotService::copySave(const QString& romPath, int fromSlot, int toSlot)
{
    if (!saveDataEditable(romPath)) {
        return {false, translate("Close the running game or link play before changing saves")};
    }
    if (fromSlot < 0 || fromSlot >= saveSlotCount || toSlot < 0
        || toSlot >= saveSlotCount || fromSlot == toSlot) {
        return {};
    }

    QString error;
    if (!copySaveFiles(linkSavePath(romPath, fromSlot),
            rtcFilePathForSlot(romPath, fromSlot),
            linkSavePath(romPath, toSlot),
            rtcFilePathForSlot(romPath, toSlot), error)) {
        return {false, translate("Copy failed: %1").arg(error)};
    }
    return {true, translate("Copied %1 to %2")
                      .arg(saveSlotLabel(romPath, fromSlot),
                          saveSlotLabel(romPath, toSlot))};
}

SaveSlotResult SaveSlotService::deleteSave(const QString& romPath, int slot)
{
    if (!saveDataEditable(romPath)) {
        return {false, translate("Close the running game or link play before changing saves")};
    }
    if (slot < 0 || slot >= saveSlotCount) {
        return {};
    }

    bool removed = false;
    for (const QString& path : {linkSavePath(romPath, slot),
             rtcFilePathForSlot(romPath, slot)}) {
        if (!QFileInfo::exists(path)) {
            continue;
        }
        QFile file(path);
        if (!file.remove()) {
            return {false, translate("Delete failed: %1").arg(file.errorString())};
        }
        removed = true;
    }
    if (!removed) {
        return {false, translate("No save data to delete")};
    }
    return {true, translate("Deleted %1").arg(saveSlotLabel(romPath, slot))};
}

SaveSlotResult SaveSlotService::backupSave(const QString& romPath, int slot)
{
    if (!saveDataEditable(romPath)) {
        return {false, translate("Close the running game or link play before changing saves")};
    }
    if (slot < 0 || slot >= saveSlotCount) {
        return {};
    }

    const QString sourceSav = linkSavePath(romPath, slot);
    if (!QFileInfo::exists(sourceSav)) {
        return {false, translate("No save data to back up")};
    }

    const QString backupSav = backupPathForSlot(
        settings.savePath(), romPath, slot, QDateTime::currentDateTime());
    const QFileInfo backupInfo(backupSav);
    const QString backupRtc = backupInfo.absolutePath() + QLatin1Char('/')
        + backupInfo.completeBaseName() + QStringLiteral(".rtc");

    QString error;
    if (!copySaveFiles(sourceSav, rtcFilePathForSlot(romPath, slot),
            backupSav, backupRtc, error)) {
        return {false, translate("Backup failed: %1").arg(error)};
    }
    return {true, translate("Backup saved: %1").arg(backupSav)};
}

SaveSlotResult SaveSlotService::importSave(const QString& romPath, int slot,
    const QString& sourceFile)
{
    if (!saveDataEditable(romPath)) {
        return {false, translate("Close the running game or link play before changing saves")};
    }
    if (slot < 0 || slot >= saveSlotCount || sourceFile.isEmpty()) {
        return {};
    }
    if (!QFileInfo::exists(sourceFile)) {
        return {false, translate("Import failed: the selected file does not exist")};
    }
    const QFileInfo sourceInfo(sourceFile);
    const QString sourceRtc = sourceInfo.absolutePath() + QLatin1Char('/')
        + sourceInfo.completeBaseName() + QStringLiteral(".rtc");

    QString error;
    if (!copySaveFiles(sourceFile, sourceRtc, linkSavePath(romPath, slot),
            rtcFilePathForSlot(romPath, slot), error)) {
        return {false, translate("Import failed: %1").arg(error)};
    }
    return {true, translate("Imported %1 into %2")
                      .arg(sourceInfo.fileName(), saveSlotLabel(romPath, slot))};
}

SaveSlotResult SaveSlotService::exportSave(const QString& romPath, int slot,
    const QString& targetFile)
{
    if (!saveDataEditable(romPath)) {
        return {false, translate("Close the running game or link play before changing saves")};
    }
    if (slot < 0 || slot >= saveSlotCount) {
        return {};
    }
    QString targetSav = targetFile;
    if (targetSav.isEmpty()) {
        return {};
    }
    if (QFileInfo(targetSav).suffix().isEmpty()) {
        targetSav += QStringLiteral(".sav");
    }
    const QFileInfo targetInfo(targetSav);
    const QString targetRtc = targetInfo.absolutePath() + QLatin1Char('/')
        + targetInfo.completeBaseName() + QStringLiteral(".rtc");

    const QString sourceSav = linkSavePath(romPath, slot);
    if (!QFileInfo::exists(sourceSav)) {
        return {false, translate("No save data to export")};
    }

    QString error;
    if (!copySaveFiles(sourceSav, rtcFilePathForSlot(romPath, slot),
            targetSav, targetRtc, error)) {
        return {false, translate("Export failed: %1").arg(error)};
    }
    return {true, translate("Exported %1 to %2")
                      .arg(saveSlotLabel(romPath, slot), targetSav)};
}

SaveSlotResult SaveSlotService::restoreBackup(const QString& romPath,
    const QString& backupPath, int targetSlot)
{
    if (!saveDataEditable(romPath)) {
        return {false, translate("Close the running game or link play before changing saves")};
    }
    if (targetSlot < 0 || targetSlot >= saveSlotCount || !isBackupPath(backupPath)
        || !QFileInfo::exists(backupPath)) {
        return {false, translate("Restore failed: backup not found")};
    }

    const QFileInfo backupInfo(backupPath);
    const QString backupRtc = backupInfo.absolutePath() + QLatin1Char('/')
        + backupInfo.completeBaseName() + QStringLiteral(".rtc");
    QString error;
    if (!copySaveFiles(backupPath, backupRtc,
            linkSavePath(romPath, targetSlot),
            rtcFilePathForSlot(romPath, targetSlot), error)) {
        return {false, translate("Restore failed: %1").arg(error)};
    }
    return {true, translate("Restored backup into %1")
                      .arg(saveSlotLabel(romPath, targetSlot))};
}

SaveSlotResult SaveSlotService::deleteBackup(const QString& romPath,
    const QString& backupPath)
{
    if (!saveDataEditable(romPath)) {
        return {false, translate("Close the running game or link play before changing saves")};
    }
    if (!isBackupPath(backupPath)) {
        return {false, translate("Could not delete backup")};
    }

    const QFileInfo backupInfo(backupPath);
    const QString backupRtc = backupInfo.absolutePath() + QLatin1Char('/')
        + backupInfo.completeBaseName() + QStringLiteral(".rtc");
    bool removed = false;
    for (const QString& path : {backupPath, backupRtc}) {
        if (!QFileInfo::exists(path)) {
            continue;
        }
        QFile file(path);
        if (!file.remove()) {
            return {false, translate("Delete backup failed: %1").arg(file.errorString())};
        }
        removed = true;
    }
    if (!removed) {
        return {false, translate("Backup not found")};
    }
    return {true, translate("Deleted backup %1").arg(backupInfo.fileName())};
}

bool SaveSlotService::isBackupPath(const QString& path) const
{
    const QString root = QDir::cleanPath(
        QDir(settings.savePath()).filePath(QStringLiteral("backups")));
    const QString clean = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
    return clean.startsWith(root + QLatin1Char('/'));
}

}  // namespace qnemu
