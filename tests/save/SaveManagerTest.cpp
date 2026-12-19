/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <array>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <utility>
#include <vector>

#include <QTemporaryDir>
#include <gtest/gtest.h>

#include "qnemu/gb/cartridge/mbc/GbHuc3.h"
#include "qnemu/gb/cartridge/mbc/GbMbc6.h"
#include "qnemu/gb/cartridge/mbc/GbMbc7.h"
#include "qnemu/save/SaveManager.h"

namespace qnemuTest
{

namespace
{

class FakeSaveTarget : public qnemu::SaveTarget
{
public:
    explicit FakeSaveTarget(std::vector<uint8_t> initialRam = {1, 2, 3, 4}) :
        ram(std::move(initialRam))
    {
    }

    bool hasBattery() const override { return battery; }

    std::size_t ramSize() const override { return ram.size(); }

    std::vector<uint8_t> dumpRam() const override { return ram; }

    void loadRam(const std::vector<uint8_t>& data) override { ram = data; }

    bool hasRtc() const override { return rtc; }

    std::vector<uint8_t> dumpRtc() override { return rtcData; }

    void loadRtc(const std::vector<uint8_t>& data) override { rtcData = data; }

    void advanceRtc(uint64_t seconds) override { advanced += seconds; }

    bool battery = true;
    bool rtc = false;
    std::vector<uint8_t> ram;
    std::vector<uint8_t> rtcData {0x12, 0x34, 0x05, 0x10, 0x01};
    uint64_t advanced = 0;
};

}  // namespace

TEST(SaveManagerTest, RamRoundTripUsesRomStemInUnifiedDirectory)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());

    qnemu::SaveManager manager(
        directory.path().toStdString(), "/roms/Tetris (World).gb");
    FakeSaveTarget target;
    target.ram = {0x10, 0x20, 0x30, 0x40};

    EXPECT_TRUE(manager.save(target));
    EXPECT_EQ(std::filesystem::path(manager.ramPath()).filename(),
        "Tetris (World).sav");
    EXPECT_TRUE(std::filesystem::exists(manager.ramPath()));

    FakeSaveTarget loaded(std::vector<uint8_t>(4, 0));
    EXPECT_TRUE(manager.load(loaded));
    EXPECT_EQ(loaded.ram, target.ram);
}

TEST(SaveManagerTest, Mbc6SaveIncludesSramAndFlash)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());

    const auto makeMbc6 = [] {
        std::vector<std::array<uint8_t, qnemu::RomBankSize>> romBanks(2);
        return qnemu::GbMbc6(std::move(romBanks),
            std::vector<std::array<uint8_t, qnemu::RamBankSize>>(4), 0x20);
    };

    auto target = makeMbc6();
    std::vector<uint8_t> expected(target.ramSize());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        expected.at(i) = static_cast<uint8_t>(i * 31U + 7U);
    }
    target.loadRam(expected);

    qnemu::SaveManager manager(
        directory.path().toStdString(), "/roms/Net de Get.gb");
    ASSERT_TRUE(manager.save(target));
    EXPECT_EQ(std::filesystem::file_size(manager.ramPath()), 0x8000 + 0x100000);

    auto loaded = makeMbc6();
    ASSERT_TRUE(manager.load(loaded));
    EXPECT_EQ(loaded.dumpRam(), expected);
}

TEST(SaveManagerTest, Mbc7SaveContainsEeprom)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());

    const auto makeMbc7 = [] {
        std::vector<std::array<uint8_t, qnemu::RomBankSize>> romBanks(2);
        return qnemu::GbMbc7(std::move(romBanks), {}, 0x22);
    };

    auto target = makeMbc7();
    std::vector<uint8_t> expected(0x100);
    for (std::size_t i = 0; i < expected.size(); ++i) {
        expected.at(i) = static_cast<uint8_t>(i ^ 0xA5);
    }
    target.loadRam(expected);

    qnemu::SaveManager manager(
        directory.path().toStdString(), "/roms/Kirby Tilt 'n' Tumble.gb");
    ASSERT_TRUE(manager.save(target));
    EXPECT_EQ(std::filesystem::file_size(manager.ramPath()), 0x100);

    auto loaded = makeMbc7();
    ASSERT_TRUE(manager.load(loaded));
    EXPECT_EQ(loaded.dumpRam(), expected);
}

TEST(SaveManagerTest, RtcRoundTripUsesSeparateFile)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());

    qnemu::SaveManager manager(directory.path().toStdString(), "/roms/Pokemon.gbc");
    FakeSaveTarget target;
    target.rtc = true;
    target.battery = false;

    EXPECT_TRUE(manager.save(target));
    EXPECT_TRUE(std::filesystem::exists(manager.rtcPath()));
    EXPECT_FALSE(std::filesystem::exists(manager.ramPath()));

    FakeSaveTarget loaded(std::vector<uint8_t> {});
    loaded.rtc = true;
    loaded.battery = false;
    EXPECT_TRUE(manager.load(loaded));
    EXPECT_EQ(loaded.rtcData, target.rtcData);
}

TEST(SaveManagerTest, NoBatteryAndNoRtcWritesNothing)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());

    qnemu::SaveManager manager(directory.path().toStdString(), "/roms/Plain.gb");
    FakeSaveTarget target;
    target.battery = false;

    EXPECT_FALSE(manager.save(target));
    EXPECT_TRUE(std::filesystem::is_empty(directory.path().toStdString()));
}

TEST(SaveManagerTest, MissingFilesLeaveTargetUnchanged)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());

    qnemu::SaveManager manager(directory.path().toStdString(), "/roms/Tetris.gb");
    FakeSaveTarget target(std::vector<uint8_t> {0xAA, 0xBB});

    EXPECT_FALSE(manager.load(target));
    EXPECT_EQ(target.ram, std::vector<uint8_t>({0xAA, 0xBB}));
}

namespace
{

qnemu::GbHuc3 makeHuc3()
{
    std::vector<std::array<uint8_t, qnemu::RomBankSize>> romBanks(4);
    std::vector<std::array<uint8_t, qnemu::RamBankSize>> ramBanks(4);
    return qnemu::GbHuc3(std::move(romBanks), std::move(ramBanks), 0xFE);
}

}  // namespace

TEST(SaveManagerTest, Huc3SaveContainsRamAndVariableRtc)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());

    auto target = makeHuc3();
    std::vector<uint8_t> expectedRam(target.ramSize());
    for (std::size_t i = 0; i < expectedRam.size(); ++i) {
        expectedRam.at(i) = static_cast<uint8_t>(i * 13U + 5U);
    }
    target.loadRam(expectedRam);
    target.advanceRtc(125);

    qnemu::SaveManager manager(
        directory.path().toStdString(), "/roms/Robopon Sun.gb");
    ASSERT_TRUE(manager.save(target));

    constexpr std::size_t rtcHeaderSize = 4 + 1 + 8;
    constexpr std::size_t huc3RtcSize = qnemu::GbHuc3::registerCount + 1;
    EXPECT_EQ(std::filesystem::file_size(manager.ramPath()), 0x8000);
    EXPECT_EQ(std::filesystem::file_size(manager.rtcPath()),
        rtcHeaderSize + huc3RtcSize);

    auto loaded = makeHuc3();
    ASSERT_TRUE(manager.load(loaded));
    EXPECT_EQ(loaded.dumpRam(), expectedRam);

    const std::vector<uint8_t> expectedRtc = target.dumpRtc();
    const std::vector<uint8_t> loadedRtc = loaded.dumpRtc();
    ASSERT_EQ(loadedRtc.size(), expectedRtc.size());
    for (std::size_t i = 0; i < qnemu::GbHuc3::registerCount; ++i) {
        EXPECT_EQ(loadedRtc.at(i), expectedRtc.at(i));
    }
    EXPECT_GE(loadedRtc.back(), expectedRtc.back());
    EXPECT_LE(loadedRtc.back(), static_cast<uint8_t>(expectedRtc.back() + 1U));
}

TEST(SaveManagerTest, Huc3RtcVariableBlobAdvancesElapsedTime)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());

    auto source = makeHuc3();
    source.advanceRtc(100U * 60U);
    const std::vector<uint8_t> rtc = source.dumpRtc();

    qnemu::SaveManager manager(
        directory.path().toStdString(), "/roms/Pocket Family GB2.gb");
    std::vector<uint8_t> fileData = {'Q', 'N', 'R', 'T', 2};
    const uint64_t savedTime = static_cast<uint64_t>(std::time(nullptr)) - 3600U;
    for (std::size_t i = 0; i < 8; ++i) {
        fileData.push_back(static_cast<uint8_t>((savedTime >> (8 * i)) & 0xFF));
    }
    fileData.insert(fileData.end(), rtc.begin(), rtc.end());

    {
        std::ofstream output(manager.rtcPath(), std::ios::binary);
        ASSERT_TRUE(output.is_open());
        output.write(reinterpret_cast<const char*>(fileData.data()),
            static_cast<std::streamsize>(fileData.size()));
    }

    auto loaded = makeHuc3();
    ASSERT_TRUE(manager.load(loaded));
    const std::vector<uint8_t> loadedRtc = loaded.dumpRtc();
    const uint16_t minutes = static_cast<uint16_t>(loadedRtc.at(0x10)
        | (loadedRtc.at(0x11) << 4) | (loadedRtc.at(0x12) << 8));
    EXPECT_EQ(minutes, 160);
}

}  // namespace qnemuTest
