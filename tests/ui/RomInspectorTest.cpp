/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <QtCore/QByteArray>
#include <QtCore/QCoreApplication>
#include <QtCore/QFile>
#include <QtCore/QSettings>
#include <QtCore/QTemporaryDir>

#include "qnemu/core/RomInspector.h"
#include "qnemu/gb/cartridge/GbRomInspector.h"
#include "qnemu/ui/GameLibrary.h"

namespace qnemuTest
{

namespace
{

std::vector<uint8_t> makeGbRom(const char* title, uint8_t cgbFlag)
{
    std::vector<uint8_t> data(0x150, 0);
    for (std::size_t index = 0; title[index] != '\0' && 0x134 + index < 0x143; ++index) {
        data.at(0x134 + index) = static_cast<uint8_t>(title[index]);
    }
    data.at(0x143) = cgbFlag;
    data.at(0x147) = 0x00;
    data.at(0x14A) = 0x01;
    data.at(0x14B) = 0x31;
    return data;
}

class FakeInspector final : public qnemu::RomInspector
{
public:
    std::vector<std::string> extensions() const override { return {"bin"}; }
    bool supportsExtension(std::string_view extension) const override
    {
        return extension == "bin";
    }
    qnemu::PlatformId platformForExtension(std::string_view) const override
    {
        return qnemu::PlatformId::gameBoyColor;
    }
    qnemu::RomProbeResult inspectFile(const std::string&) const override
    {
        return probe();
    }
    qnemu::RomProbeResult inspectBuffer(const std::vector<uint8_t>&) const override
    {
        return probe();
    }

private:
    static qnemu::RomProbeResult probe()
    {
        qnemu::RomProbeResult result;
        result.valid = true;
        result.metadata.platform = qnemu::PlatformId::gameBoyColor;
        result.metadata.title = "Fake ROM";
        result.metadata.publisher = "Test";
        result.metadata.region = "World";
        return result;
    }
};

}  // namespace

TEST(GbRomInspectorTest, ClassifiesHeaderAndReadsMetadata)
{
    const qnemu::GbRomInspector inspector;
    EXPECT_TRUE(inspector.supportsExtension("gb"));
    EXPECT_TRUE(inspector.supportsExtension("GBC"));
    EXPECT_TRUE(inspector.supportsExtension("sgb"));
    EXPECT_FALSE(inspector.supportsExtension("nes"));
    EXPECT_EQ(inspector.platformForExtension("gb"), qnemu::PlatformId::gameBoy);
    EXPECT_EQ(inspector.platformForExtension("gbc"), qnemu::PlatformId::gameBoyColor);

    const qnemu::RomProbeResult dmg = inspector.inspectBuffer(makeGbRom("DMG!", 0x00));
    ASSERT_TRUE(dmg.valid);
    EXPECT_EQ(dmg.metadata.platform, qnemu::PlatformId::gameBoy);
    EXPECT_EQ(dmg.metadata.title, "DMG!");
    EXPECT_EQ(dmg.metadata.region, "World");

    const qnemu::RomProbeResult dual = inspector.inspectBuffer(makeGbRom("DUAL", 0x80));
    ASSERT_TRUE(dual.valid);
    EXPECT_EQ(dual.metadata.platform, qnemu::PlatformId::gameBoy);

    const qnemu::RomProbeResult cgb = inspector.inspectBuffer(makeGbRom("CGB!", 0xC0));
    ASSERT_TRUE(cgb.valid);
    EXPECT_EQ(cgb.metadata.platform, qnemu::PlatformId::gameBoyColor);

    const qnemu::RomProbeResult invalid = inspector.inspectBuffer({1, 2, 3});
    EXPECT_FALSE(invalid.valid);
    EXPECT_FALSE(invalid.error.empty());

    const qnemu::RomProbeResult missing =
        inspector.inspectFile("qnemu-no-such-rom-file.gb");
    EXPECT_FALSE(missing.valid);
    EXPECT_FALSE(missing.error.empty());
}

TEST(GbRomInspectorTest, GameLibraryAcceptsInjectedInspector)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    QCoreApplication::setOrganizationName(QStringLiteral("QNEmuTest"));
    QCoreApplication::setApplicationName(QStringLiteral("QNEmuTestInspector"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());

    const QString path = directory.filePath(QStringLiteral("game.bin"));
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    ASSERT_EQ(file.write("not a game boy rom"), 18);
    file.close();

    qnemu::GameLibrary library(nullptr, QString(), std::make_unique<FakeInspector>());
    library.setPaths(directory.path(), directory.path());
    library.waitForScan();

    ASSERT_EQ(library.gbCount(), 0);
    ASSERT_EQ(library.gbcCount(), 1);
    const QModelIndex index = library.gbcGames()->index(0, 0);
    EXPECT_EQ(library.gbcGames()->data(index, qnemu::GameListModel::TitleRole).toString(),
        QStringLiteral("Fake ROM"));
    EXPECT_EQ(library.gbcGames()->data(index, qnemu::GameListModel::PlatformRole).toString(),
        QStringLiteral("GBC"));
}

}  // namespace qnemuTest
