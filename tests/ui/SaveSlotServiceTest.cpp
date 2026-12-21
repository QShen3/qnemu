/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <memory>

#include <gtest/gtest.h>

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QSettings>
#include <QtCore/QTemporaryDir>
#include <QtCore/QVariantList>
#include <QtCore/QVariantMap>

#include "qnemu/ui/AppSettings.h"
#include "qnemu/ui/SavePaths.h"
#include "qnemu/ui/SaveSlotService.h"

namespace qnemuTest
{

namespace
{

void writeBytes(const QString& path, const QByteArray& data)
{
    ASSERT_TRUE(QDir().mkpath(QFileInfo(path).absolutePath()));
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    ASSERT_EQ(file.write(data), data.size());
}

QByteArray readBytes(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return file.readAll();
}

}  // namespace

class SaveSlotServiceTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        ASSERT_TRUE(settingsDir.isValid());
        ASSERT_TRUE(saveDir.isValid());
        ASSERT_TRUE(romDir.isValid());
        QCoreApplication::setOrganizationName(QStringLiteral("QNEmuTest"));
        QCoreApplication::setApplicationName(QStringLiteral("QNEmuTestSaveSlots"));
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
            settingsDir.path());

        QSettings seed;
        seed.setValue(QStringLiteral("paths/gbLibrary"),
            romDir.filePath(QStringLiteral("gb")));
        seed.setValue(QStringLiteral("paths/gbcLibrary"),
            romDir.filePath(QStringLiteral("gbc")));
        seed.setValue(QStringLiteral("paths/save"), saveDir.path());
        seed.sync();

        settings = std::make_unique<qnemu::AppSettings>(nullptr, false, false);
        service = std::make_unique<qnemu::SaveSlotService>(*settings);
        romPath = romDir.filePath(QStringLiteral("game.gb"));
    }

    QTemporaryDir settingsDir;
    QTemporaryDir saveDir;
    QTemporaryDir romDir;
    std::unique_ptr<qnemu::AppSettings> settings;
    std::unique_ptr<qnemu::SaveSlotService> service;
    QString romPath;
};

TEST_F(SaveSlotServiceTest, CopiesBacksUpAndRestoresAllFourSlots)
{
    const QString slot0 = service->linkSavePath(romPath, 0);
    writeBytes(slot0, QByteArray("save0"));
    writeBytes(service->rtcFilePathForSlot(romPath, 0), QByteArray("\x01\x02\x03"));

    const qnemu::SaveSlotResult copied = service->copySave(romPath, 0, 3);
    ASSERT_TRUE(copied.ok) << copied.message.toStdString();
    EXPECT_EQ(readBytes(service->linkSavePath(romPath, 3)), QByteArray("save0"));
    EXPECT_EQ(readBytes(service->rtcFilePathForSlot(romPath, 3)),
        QByteArray("\x01\x02\x03"));

    const qnemu::SaveSlotResult renamed =
        service->renameSaveSlot(romPath, 3, QStringLiteral("Boss slot"));
    ASSERT_TRUE(renamed.ok);
    const QVariantList slotList = service->saveSlots(romPath);
    ASSERT_EQ(slotList.size(), qnemu::saveSlotCount);
    EXPECT_EQ(slotList.at(3).toMap().value(QStringLiteral("label")).toString(),
        QStringLiteral("Boss slot"));

    const qnemu::SaveSlotResult backup = service->backupSave(romPath, 3);
    ASSERT_TRUE(backup.ok) << backup.message.toStdString();
    const QVariantList backups = service->saveBackups(romPath);
    ASSERT_EQ(backups.size(), 1);
    const QString backupPath =
        backups.at(0).toMap().value(QStringLiteral("path")).toString();

    ASSERT_TRUE(service->deleteSave(romPath, 3).ok);
    EXPECT_FALSE(QFileInfo::exists(service->linkSavePath(romPath, 3)));

    const qnemu::SaveSlotResult restored =
        service->restoreBackup(romPath, backupPath, 3);
    ASSERT_TRUE(restored.ok) << restored.message.toStdString();
    EXPECT_EQ(readBytes(service->linkSavePath(romPath, 3)), QByteArray("save0"));

    ASSERT_TRUE(service->deleteBackup(romPath, backupPath).ok);
    EXPECT_TRUE(service->saveBackups(romPath).isEmpty());
}

TEST_F(SaveSlotServiceTest, BlocksEditsWhileGameIsRunning)
{
    writeBytes(service->linkSavePath(romPath, 0), QByteArray("save0"));
    service->setBlockedReasonProvider([](const QString&) {
        return QStringLiteral("game");
    });

    EXPECT_EQ(service->saveDataBlockedReason(romPath), QStringLiteral("game"));
    const qnemu::SaveSlotResult blocked = service->copySave(romPath, 0, 1);
    EXPECT_FALSE(blocked.ok);
    EXPECT_TRUE(blocked.message.contains(QStringLiteral("Close")));

    service->setBlockedReasonProvider({});
    EXPECT_TRUE(service->copySave(romPath, 0, 1).ok);
}

TEST_F(SaveSlotServiceTest, RejectsInvalidSlotsAndMissingSaves)
{
    EXPECT_TRUE(service->linkSavePath(romPath, qnemu::saveSlotCount).isEmpty());
    const qnemu::SaveSlotResult invalid = service->copySave(romPath, 0, 4);
    EXPECT_FALSE(invalid.ok);
    EXPECT_TRUE(invalid.message.isEmpty());

    const qnemu::SaveSlotResult missing = service->exportSave(romPath, 2,
        romDir.filePath(QStringLiteral("out.sav")));
    EXPECT_FALSE(missing.ok);
    EXPECT_EQ(missing.message, QStringLiteral("No save data to export"));
}

}  // namespace qnemuTest
