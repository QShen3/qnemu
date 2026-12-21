/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <QString>
#include <QVariantList>
#include <functional>

namespace qnemu
{

class AppSettings;

/**
 * Result of a mutating save-slot operation.  `message` is ready for the
 * status bar; an empty message means the request was rejected before it
 * reached the filesystem (for example an invalid slot number).
 */
struct SaveSlotResult
{
    bool ok = false;
    QString message;
};

/**
 * Save-slot paths, backup/restore/import/export and slot naming.
 *
 * All file-system work and slot validation lives here so AppController only
 * forwards QML requests and updates its status text.  The save root and slot
 * names come from AppSettings and are read on demand, so changing the save
 * directory in Settings takes effect immediately.
 */
class SaveSlotService
{
public:
    explicit SaveSlotService(AppSettings& settings);

    /// Returns "link" or "game" while saves cannot be edited, or an empty
    /// string when edits are allowed.  AppController supplies the running
    /// session state through this callback.
    void setBlockedReasonProvider(std::function<QString(const QString&)> provider);

    QString saveDataBlockedReason(const QString& romPath) const;
    bool saveDataEditable(const QString& romPath) const;

    QString saveDirectoryForSlot(int slot) const;
    QString linkSavePath(const QString& romPath, int slot) const;
    QString rtcFilePathForSlot(const QString& romPath, int slot) const;
    QString saveSlotLabel(const QString& romPath, int slot) const;
    QString defaultSaveSlotLabel(int slot) const;

    QVariantList saveSlots(const QString& romPath) const;
    QVariantList saveBackups(const QString& romPath) const;

    SaveSlotResult renameSaveSlot(const QString& romPath, int slot, const QString& name);
    SaveSlotResult copySave(const QString& romPath, int fromSlot, int toSlot);
    SaveSlotResult deleteSave(const QString& romPath, int slot);
    SaveSlotResult backupSave(const QString& romPath, int slot);
    SaveSlotResult importSave(const QString& romPath, int slot, const QString& sourceFile);
    SaveSlotResult exportSave(const QString& romPath, int slot, const QString& targetFile);
    SaveSlotResult restoreBackup(const QString& romPath, const QString& backupPath,
        int targetSlot);
    SaveSlotResult deleteBackup(const QString& romPath, const QString& backupPath);

private:
    bool isBackupPath(const QString& path) const;
    static QString translate(const char* text);

    AppSettings& settings;
    std::function<QString(const QString&)> blockedReasonProvider;
};

}  // namespace qnemu
