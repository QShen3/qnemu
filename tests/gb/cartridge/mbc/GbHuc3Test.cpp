/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "qnemu/gb/cartridge/mbc/GbHuc3.h"
#include "qnemu/gb/infrared/GbLocalInfraredLink.h"
#include "qnemu/gb/const.h"

namespace qnemuTest
{

namespace
{

using RamBanks = std::vector<std::array<uint8_t, qnemu::RamBankSize>>;

std::vector<std::array<uint8_t, qnemu::RomBankSize>> makeRomBanks(std::size_t count)
{
    std::vector<std::array<uint8_t, qnemu::RomBankSize>> banks(count);
    for (std::size_t bank = 0; bank < count; ++bank) {
        banks.at(bank).fill(static_cast<uint8_t>(bank));
    }
    return banks;
}

void selectMode(qnemu::GbHuc3& mbc, uint8_t mode)
{
    mbc.write(qnemu::GbHuc3::modeSelectAddress, mode);
}

void commitCommand(qnemu::GbHuc3& mbc)
{
    selectMode(mbc, qnemu::GbHuc3::modeRtcSemaphore);
    mbc.write(0xA000, 0xFE);
}

void executeCommand(qnemu::GbHuc3& mbc, uint8_t commandArgument)
{
    selectMode(mbc, qnemu::GbHuc3::modeRtcCommand);
    mbc.write(0xA000, commandArgument);
    commitCommand(mbc);
}

uint8_t readResponse(qnemu::GbHuc3& mbc)
{
    selectMode(mbc, qnemu::GbHuc3::modeRtcResponse);
    return mbc.read(0xA000);
}

void setRegisterIndex(qnemu::GbHuc3& mbc, uint8_t index)
{
    executeCommand(mbc, static_cast<uint8_t>(0x40 | (index & 0x0F)));
    executeCommand(mbc, static_cast<uint8_t>(0x50 | ((index >> 4) & 0x0F)));
}

void writeRegister(qnemu::GbHuc3& mbc, uint8_t index, uint8_t value)
{
    setRegisterIndex(mbc, index);
    executeCommand(mbc, static_cast<uint8_t>(0x20 | (value & 0x0F)));
}

void writeRegisterValue(qnemu::GbHuc3& mbc, uint8_t start, std::size_t nibbleCount,
    uint16_t value)
{
    setRegisterIndex(mbc, start);
    for (std::size_t i = 0; i < nibbleCount; ++i) {
        executeCommand(mbc, static_cast<uint8_t>(0x30
            | ((value >> (4 * i)) & 0x0F)));
    }
}

uint8_t readRegister(qnemu::GbHuc3& mbc, uint8_t index)
{
    setRegisterIndex(mbc, index);
    executeCommand(mbc, 0x10);
    return static_cast<uint8_t>(readResponse(mbc) & 0x0F);
}

uint16_t readNibblesViaProtocol(qnemu::GbHuc3& mbc, uint8_t start,
    std::size_t nibbleCount)
{
    setRegisterIndex(mbc, start);
    uint16_t value = 0;
    for (std::size_t i = 0; i < nibbleCount; ++i) {
        executeCommand(mbc, 0x11);
        value = static_cast<uint16_t>(value
            | (static_cast<uint16_t>(readResponse(mbc) & 0x0F) << (4 * i)));
    }
    return value;
}

uint16_t readCurrentMinutes(qnemu::GbHuc3& mbc)
{
    return readNibblesViaProtocol(mbc, 0x10, 3);
}

uint16_t readCurrentDays(qnemu::GbHuc3& mbc)
{
    return readNibblesViaProtocol(mbc, 0x13, 3);
}

void writeScratchTime(qnemu::GbHuc3& mbc, uint16_t minutes, uint16_t days)
{
    writeRegisterValue(mbc, 0x00, 3, minutes);
    writeRegisterValue(mbc, 0x03, 3, days);
    writeRegister(mbc, 0x06, 1);
    writeRegister(mbc, 0x07, 0);
    executeCommand(mbc, 0x61);
}

}  // namespace

TEST(GbHuc3Test, RomBankingAndRamWindowModes)
{
    RamBanks ramBanks(4);
    for (std::size_t bank = 0; bank < ramBanks.size(); ++bank) {
        ramBanks.at(bank).fill(static_cast<uint8_t>(0x10 + bank));
    }
    qnemu::GbHuc3 mbc(makeRomBanks(128), std::move(ramBanks), 0xFE);

    EXPECT_TRUE(mbc.hasBattery());
    EXPECT_TRUE(mbc.hasRtc());
    EXPECT_EQ(mbc.ramSize(), 4 * qnemu::RamBankSize);

    EXPECT_EQ(mbc.read(0x0000), 0);
    EXPECT_EQ(mbc.read(0x4000), 1);
    mbc.write(qnemu::GbHuc3::romBankNumberAddress, 0x00);
    EXPECT_EQ(mbc.read(0x4000), 0);
    mbc.write(qnemu::GbHuc3::romBankNumberAddress, 0x7F);
    EXPECT_EQ(mbc.read(0x4000), 0x7F);
    mbc.write(qnemu::GbHuc3::romBankNumberAddress, 0xFF);
    EXPECT_EQ(mbc.read(0x4000), 0x7F);
    mbc.write(qnemu::GbHuc3::romBankNumberAddress, 0x45);
    EXPECT_EQ(mbc.read(0x7FFF), 0x45);

    // Only the lower four mode bits are significant, so 0x1A is RAM RW.
    mbc.write(qnemu::GbHuc3::modeSelectAddress, 0x1A);
    mbc.write(qnemu::GbHuc3::ramBankNumberAddress, 0x0A);
    mbc.write(0xA123, 0x5A);
    EXPECT_EQ(mbc.read(0xA123), 0x5A);
    EXPECT_EQ(mbc.read(0xA000), 0x12);

    mbc.write(qnemu::GbHuc3::modeSelectAddress, qnemu::GbHuc3::modeRamReadOnly);
    EXPECT_EQ(mbc.read(0xA123), 0x5A);
    mbc.write(0xA123, 0x77);
    EXPECT_EQ(mbc.read(0xA123), 0x5A);

    mbc.write(qnemu::GbHuc3::modeSelectAddress, qnemu::GbHuc3::modeRamReadWrite);
    mbc.write(qnemu::GbHuc3::ramBankNumberAddress, 2);
    mbc.write(0x6000, 0);
    EXPECT_EQ(mbc.read(0xA123), 0x5A);
    EXPECT_EQ(mbc.read(0x4000), 0x45);
    mbc.write(qnemu::GbHuc3::ramBankNumberAddress, 3);
    EXPECT_EQ(mbc.read(0xA123), 0x13);

    mbc.write(qnemu::GbHuc3::modeSelectAddress, 0x03);
    EXPECT_EQ(mbc.read(0xA000), 0xFF);
    mbc.write(0xA000, 0x00);

    mbc.write(qnemu::GbHuc3::modeSelectAddress, qnemu::GbHuc3::modeInfrared);
    EXPECT_EQ(mbc.read(0xA000), 0xC0);
    mbc.write(0xA000, 0x01);
    EXPECT_EQ(mbc.read(0xBFFF), 0xC0);
}

TEST(GbHuc3Test, RtcCommandProtocol)
{
    qnemu::GbHuc3 mbc(makeRomBanks(4), RamBanks(1), 0xFE);

    selectMode(mbc, qnemu::GbHuc3::modeRtcSemaphore);
    EXPECT_EQ(mbc.read(0xA000), 0x81);
    EXPECT_EQ(mbc.read(0xBFFF), 0x81);

    executeCommand(mbc, 0x62);
    EXPECT_EQ(readResponse(mbc), 0xE1);

    // D7 is not connected on the HuC-3, so $E2 is the same status command.
    executeCommand(mbc, 0xE2);
    EXPECT_EQ(readResponse(mbc), 0xE1);

    setRegisterIndex(mbc, 0x12);
    executeCommand(mbc, 0x33);  // write 3 and increment
    executeCommand(mbc, 0x25);  // write 5 without increment
    setRegisterIndex(mbc, 0x12);
    executeCommand(mbc, 0x00);  // read 3 without increment
    EXPECT_EQ(readResponse(mbc), 0x83);
    executeCommand(mbc, 0x00);  // still at $12
    EXPECT_EQ(readResponse(mbc), 0x83);
    executeCommand(mbc, 0x11);  // read 3 and increment to $13
    EXPECT_EQ(readResponse(mbc), 0x93);
    executeCommand(mbc, 0x10);  // read 5 and increment to $14
    EXPECT_EQ(readResponse(mbc), 0x95);

    setRegisterIndex(mbc, 0xFF);
    executeCommand(mbc, 0x3A);  // write $A at $FF, index wraps to $00
    EXPECT_EQ(readRegister(mbc, 0x00), 0x00);
    setRegisterIndex(mbc, 0xFF);
    executeCommand(mbc, 0x10);  // read $FF and increment-wraps to $00
    EXPECT_EQ(readResponse(mbc), 0x9A);
    executeCommand(mbc, static_cast<uint8_t>(0x80 | 0x31));
    EXPECT_EQ(readRegister(mbc, 0x00), 0x01);
}

TEST(GbHuc3Test, RtcTimeSetCopyAndEventAdjustment)
{
    qnemu::GbHuc3 mbc(makeRomBanks(4), RamBanks(1), 0xFE);

    writeScratchTime(mbc, 1234, 0x123);
    EXPECT_EQ(readCurrentMinutes(mbc), 1234);
    EXPECT_EQ(readCurrentDays(mbc), 0x123);
    EXPECT_EQ(readRegister(mbc, 0x06), 0);

    executeCommand(mbc, 0x60);
    EXPECT_EQ(readNibblesViaProtocol(mbc, 0x00, 3), 1234);
    EXPECT_EQ(readNibblesViaProtocol(mbc, 0x03, 3), 0x123);

    // Setting the time from zero also shifted the initially zero event
    // time by the same amount.
    EXPECT_EQ(readNibblesViaProtocol(mbc, 0x58, 3), 1234);
    EXPECT_EQ(readNibblesViaProtocol(mbc, 0x5B, 3), 0x123);

    writeRegisterValue(mbc, 0x58, 3, 100);
    writeRegisterValue(mbc, 0x5B, 3, 10);

    writeScratchTime(mbc, 200, 1);
    EXPECT_EQ(readCurrentMinutes(mbc), 200);
    EXPECT_EQ(readCurrentDays(mbc), 1);

    constexpr int64_t cycle = 4096LL * 1440;
    int64_t eventTotal = (10LL * 1440 + 100)
        + ((1LL * 1440 + 200) - (0x123LL * 1440 + 1234));
    eventTotal %= cycle;
    if (eventTotal < 0) {
        eventTotal += cycle;
    }
    EXPECT_EQ(readNibblesViaProtocol(mbc, 0x58, 3), eventTotal % 1440);
    EXPECT_EQ(readNibblesViaProtocol(mbc, 0x5B, 3), (eventTotal / 1440) & 0xFFF);

    // The set command requires $06 == 1 and $07 == 0; on success it clears
    // the flag.
    writeRegisterValue(mbc, 0x00, 3, 300);
    writeRegisterValue(mbc, 0x03, 3, 5);
    writeRegister(mbc, 0x06, 0);
    writeRegister(mbc, 0x07, 0);
    executeCommand(mbc, 0x61);
    EXPECT_EQ(readCurrentMinutes(mbc), 200);
    EXPECT_EQ(readCurrentDays(mbc), 1);

    writeRegister(mbc, 0x06, 1);
    writeRegister(mbc, 0x07, 1);
    executeCommand(mbc, 0x61);
    EXPECT_EQ(readCurrentMinutes(mbc), 200);
    EXPECT_EQ(readCurrentDays(mbc), 1);

    writeRegister(mbc, 0x07, 0);
    executeCommand(mbc, 0x61);
    EXPECT_EQ(readCurrentMinutes(mbc), 300);
    EXPECT_EQ(readCurrentDays(mbc), 5);
    EXPECT_EQ(readRegister(mbc, 0x06), 0);
}

TEST(GbHuc3Test, RtcClockTicksAndAdvances)
{
    qnemu::GbHuc3 mbc(makeRomBanks(4), RamBanks(1), 0xFE);

    for (uint32_t i = 0; i < qnemu::CpuFrequency; ++i) {
        mbc.step();
    }
    EXPECT_EQ(mbc.dumpRtc().back(), 1);
    EXPECT_EQ(readCurrentMinutes(mbc), 0);

    mbc.advanceRtc(59);
    EXPECT_EQ(readCurrentMinutes(mbc), 1);
    EXPECT_EQ(mbc.dumpRtc().back(), 0);

    mbc.advanceRtc(3661);
    EXPECT_EQ(readCurrentMinutes(mbc), 62);
    EXPECT_EQ(readCurrentDays(mbc), 0);
    EXPECT_EQ(mbc.dumpRtc().back(), 1);

    writeScratchTime(mbc, 1439, 0xFFF);
    mbc.advanceRtc(60);
    EXPECT_EQ(readCurrentMinutes(mbc), 0);
    EXPECT_EQ(readCurrentDays(mbc), 0);
}

TEST(GbHuc3Test, RtcAndRamPersistence)
{
    qnemu::GbHuc3 mbc(makeRomBanks(4), RamBanks(4), 0xFE);

    writeRegister(mbc, 0x26, 3);
    writeScratchTime(mbc, 705, 0xABC);
    mbc.advanceRtc(125);

    const std::vector<uint8_t> rtcDump = mbc.dumpRtc();
    EXPECT_EQ(rtcDump.size(), qnemu::GbHuc3::registerCount + 1);
    EXPECT_EQ(rtcDump.back(), 5);

    qnemu::GbHuc3 other(makeRomBanks(4), RamBanks(4), 0xFE);
    other.loadRtc(rtcDump);
    EXPECT_EQ(other.dumpRtc(), rtcDump);
    EXPECT_EQ(readCurrentMinutes(other), 707);
    EXPECT_EQ(readCurrentDays(other), 0xABC);
    EXPECT_EQ(readRegister(other, 0x26), 3);

    const std::vector<uint8_t> beforeShortLoad = other.dumpRtc();
    other.loadRtc({1, 2, 3});
    EXPECT_EQ(other.dumpRtc(), beforeShortLoad);

    mbc.write(qnemu::GbHuc3::modeSelectAddress, qnemu::GbHuc3::modeRamReadWrite);
    mbc.write(qnemu::GbHuc3::ramBankNumberAddress, 3);
    mbc.write(0xBFFF, 0x42);
    const std::vector<uint8_t> ramDump = mbc.dumpRam();
    EXPECT_EQ(ramDump.size(), 4 * qnemu::RamBankSize);

    qnemu::GbHuc3 otherRam(makeRomBanks(4), RamBanks(4), 0xFE);
    otherRam.loadRam(ramDump);
    EXPECT_EQ(otherRam.dumpRam(), ramDump);

    other.reset();
    EXPECT_EQ(readCurrentMinutes(other), 0);
    EXPECT_EQ(other.dumpRtc().back(), 0);
}

TEST(GbHuc3Test, ToneTriggerAndInfraredRegister)
{
    qnemu::GbHuc3 mbc(makeRomBanks(4), RamBanks(1), 0xFE);

    writeRegister(mbc, 0x26, 2);
    writeRegister(mbc, 0x27, 1);
    executeCommand(mbc, 0x6E);
    EXPECT_FALSE(mbc.takeToneTrigger());
    executeCommand(mbc, 0x6E);
    EXPECT_TRUE(mbc.takeToneTrigger());
    EXPECT_EQ(mbc.toneSelection(), 2);
    EXPECT_FALSE(mbc.takeToneTrigger());

    executeCommand(mbc, 0x6E);
    writeRegister(mbc, 0x26, 1);
    executeCommand(mbc, 0x6E);
    EXPECT_FALSE(mbc.takeToneTrigger());
    executeCommand(mbc, 0x6E);
    EXPECT_TRUE(mbc.takeToneTrigger());
    EXPECT_EQ(mbc.toneSelection(), 1);

    writeRegister(mbc, 0x27, 0);
    executeCommand(mbc, 0x6E);
    executeCommand(mbc, 0x6E);
    EXPECT_FALSE(mbc.takeToneTrigger());

    selectMode(mbc, qnemu::GbHuc3::modeInfrared);
    EXPECT_EQ(mbc.read(0xA000), 0xC0);
    mbc.write(0xA000, 0x01);
    EXPECT_EQ(mbc.read(0xA000), 0xC0);
}

TEST(GbHuc3Test, SpeakerToneDrivesSemaphoreBusy)
{
    auto speaker = std::make_shared<qnemu::GbHuc3Speaker>();
    qnemu::GbHuc3 mbc(makeRomBanks(4), RamBanks(1), 0xFE, speaker);

    writeRegister(mbc, 0x26, 0);
    writeRegister(mbc, 0x27, 1);
    executeCommand(mbc, 0x6E);
    executeCommand(mbc, 0x6E);

    selectMode(mbc, qnemu::GbHuc3::modeRtcSemaphore);
    EXPECT_EQ(mbc.read(0xA000) & 0x01, 0x00);
    EXPECT_TRUE(speaker->isPlaying());

    uint32_t cycles = 0;
    const uint32_t maxCycles = 3U * qnemu::CpuFrequency;
    while (speaker->isPlaying() && cycles < maxCycles) {
        mbc.step();
        ++cycles;
    }
    EXPECT_FALSE(speaker->isPlaying());
    EXPECT_LT(cycles, maxCycles);
    EXPECT_EQ(mbc.read(0xA000) & 0x01, 0x01);
}

TEST(GbHuc3Test, InfraredLinkSeesPeerLed)
{
    const auto [firstLink, secondLink] = qnemu::createLocalInfraredLinkPair();
    qnemu::GbHuc3 first(makeRomBanks(4), RamBanks(1), 0xFE, nullptr, firstLink);
    qnemu::GbHuc3 second(makeRomBanks(4), RamBanks(1), 0xFE, nullptr, secondLink);

    selectMode(first, qnemu::GbHuc3::modeInfrared);
    selectMode(second, qnemu::GbHuc3::modeInfrared);
    EXPECT_EQ(second.read(0xA000), 0xC0);
    EXPECT_EQ(second.read(0xBFFF), 0xC0);

    first.write(0xA000, 0x01);
    EXPECT_EQ(second.read(0xA000), 0xC1);
    EXPECT_EQ(second.read(0xBFFF), 0xC1);
    EXPECT_EQ(first.read(0xA000), 0xC0);

    first.write(0xA000, 0x00);
    EXPECT_EQ(second.read(0xA000), 0xC0);

    first.write(0xA000, 0x01);
    EXPECT_EQ(second.read(0xA000), 0xC1);
    selectMode(first, qnemu::GbHuc3::modeRamReadWrite);
    EXPECT_EQ(second.read(0xA000), 0xC0);

    selectMode(first, qnemu::GbHuc3::modeInfrared);
    first.write(0xA000, 0x01);
    EXPECT_EQ(second.read(0xA000), 0xC1);
    first.reset();
    EXPECT_EQ(second.read(0xA000), 0xC0);
}

}  // namespace qnemuTest
