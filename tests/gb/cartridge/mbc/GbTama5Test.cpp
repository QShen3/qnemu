/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "qnemu/gb/cartridge/mbc/GbTama5.h"
#include "qnemu/gb/const.h"

namespace qnemuTest
{

namespace
{

std::vector<std::array<uint8_t, qnemu::RomBankSize>> makeRomBanks(std::size_t count)
{
    std::vector<std::array<uint8_t, qnemu::RomBankSize>> banks(count);
    for (std::size_t bank = 0; bank < count; ++bank) {
        banks.at(bank).fill(static_cast<uint8_t>(bank));
    }
    return banks;
}

void selectRegister(qnemu::GbTama5& mbc, uint8_t reg)
{
    mbc.write(qnemu::GbTama5::registerSelectAddress, reg);
}

void writeRegister(qnemu::GbTama5& mbc, uint8_t reg, uint8_t value)
{
    selectRegister(mbc, reg);
    mbc.write(qnemu::GbTama5::registerDataAddress, value);
}

uint8_t readRegister(qnemu::GbTama5& mbc, uint8_t reg)
{
    selectRegister(mbc, reg);
    return mbc.read(qnemu::GbTama5::registerDataAddress);
}

void writeRomBank(qnemu::GbTama5& mbc, uint8_t bank)
{
    writeRegister(mbc, qnemu::GbTama5::registerRomBankLow, bank & 0x0F);
    writeRegister(mbc, qnemu::GbTama5::registerRomBankHigh, (bank >> 4) & 0x01);
}

void writeRam(qnemu::GbTama5& mbc, uint8_t address, uint8_t value)
{
    writeRegister(mbc, qnemu::GbTama5::registerWriteLow, value & 0x0F);
    writeRegister(mbc, qnemu::GbTama5::registerWriteHigh, (value >> 4) & 0x0F);
    writeRegister(mbc, qnemu::GbTama5::registerAddressHigh, (address >> 4) & 0x01);
    writeRegister(mbc, qnemu::GbTama5::registerAddressLow, address & 0x0F);
}

uint8_t readRam(qnemu::GbTama5& mbc, uint8_t address)
{
    writeRegister(mbc, qnemu::GbTama5::registerAddressHigh,
        static_cast<uint8_t>(0x02 | ((address >> 4) & 0x01)));
    writeRegister(mbc, qnemu::GbTama5::registerAddressLow, address & 0x0F);
    const uint8_t low = static_cast<uint8_t>(
        readRegister(mbc, qnemu::GbTama5::registerReadLow) & 0x0F);
    const uint8_t high = static_cast<uint8_t>(
        readRegister(mbc, qnemu::GbTama5::registerReadHigh) & 0x0F);
    return static_cast<uint8_t>((high << 4) | low);
}

void writeRtc(qnemu::GbTama5& mbc, uint8_t page, uint8_t index, uint8_t value)
{
    writeRegister(mbc, qnemu::GbTama5::registerWriteLow, index);
    writeRegister(mbc, qnemu::GbTama5::registerWriteHigh, value);
    writeRegister(mbc, qnemu::GbTama5::registerAddressHigh, 0x08);
    writeRegister(mbc, qnemu::GbTama5::registerAddressLow,
        static_cast<uint8_t>((page & 0x03) << 1));
}

uint8_t readRtc(qnemu::GbTama5& mbc, uint8_t page, uint8_t index)
{
    writeRegister(mbc, qnemu::GbTama5::registerWriteLow, index);
    writeRegister(mbc, qnemu::GbTama5::registerAddressHigh, 0x08);
    writeRegister(mbc, qnemu::GbTama5::registerAddressLow,
        static_cast<uint8_t>(((page & 0x03) << 1) | 0x01));
    return static_cast<uint8_t>(
        readRegister(mbc, qnemu::GbTama5::registerReadLow) & 0x0F);
}

void tama6Command(qnemu::GbTama5& mbc, uint8_t command, uint8_t value = 0)
{
    writeRegister(mbc, qnemu::GbTama5::registerWriteLow, value & 0x0F);
    writeRegister(mbc, qnemu::GbTama5::registerWriteHigh, (value >> 4) & 0x0F);
    writeRegister(mbc, qnemu::GbTama5::registerAddressHigh,
        static_cast<uint8_t>(0x04 | ((command >> 4) & 0x01)));
    writeRegister(mbc, qnemu::GbTama5::registerAddressLow, command & 0x0F);
}

uint8_t tama6ResultLow(qnemu::GbTama5& mbc)
{
    return static_cast<uint8_t>(
        readRegister(mbc, qnemu::GbTama5::registerReadLow) & 0x0F);
}

uint8_t tama6ResultHigh(qnemu::GbTama5& mbc)
{
    return static_cast<uint8_t>(
        readRegister(mbc, qnemu::GbTama5::registerReadHigh) & 0x0F);
}

void setTimerFields(qnemu::GbTama5& mbc, uint8_t week, uint8_t day,
    uint8_t month, uint8_t year, uint8_t hour, uint8_t minute, uint8_t second)
{
    writeRtc(mbc, 0, 0x0, second % 10);
    writeRtc(mbc, 0, 0x1, second / 10);
    writeRtc(mbc, 0, 0x2, minute % 10);
    writeRtc(mbc, 0, 0x3, minute / 10);
    writeRtc(mbc, 0, 0x4, hour % 10);
    writeRtc(mbc, 0, 0x5, hour / 10);
    writeRtc(mbc, 0, 0x6, week);
    writeRtc(mbc, 0, 0x7, day % 10);
    writeRtc(mbc, 0, 0x8, day / 10);
    writeRtc(mbc, 0, 0x9, month % 10);
    writeRtc(mbc, 0, 0xA, month / 10);
    writeRtc(mbc, 0, 0xB, year % 10);
    writeRtc(mbc, 0, 0xC, year / 10);
}

}  // namespace

TEST(GbTama5Test, ActiveRegisterAndRomBanking)
{
    qnemu::GbTama5 mbc(makeRomBanks(32),
        std::vector<std::array<uint8_t, qnemu::RamBankSize>>(), 0xFD);

    EXPECT_TRUE(mbc.hasBattery());
    EXPECT_TRUE(mbc.hasRtc());
    EXPECT_EQ(mbc.ramSize(), qnemu::GbTama5::ramSizeBytes);

    EXPECT_EQ(mbc.read(0x0000), 0x00);
    EXPECT_EQ(mbc.read(0x4000), 0x00);
    EXPECT_EQ(mbc.read(0x7FFF), 0x00);

    selectRegister(mbc, qnemu::GbTama5::registerActive);
    EXPECT_EQ(mbc.read(0xA000), 0xF1);
    EXPECT_EQ(mbc.read(0xA001), 0xFF);
    EXPECT_EQ(mbc.read(0xBFFE), 0xF1);

    writeRomBank(mbc, 0x15);
    EXPECT_EQ(mbc.read(0x4000), 0x15);
    EXPECT_EQ(mbc.read(0x7FFF), 0x15);
    EXPECT_EQ(mbc.read(0x0000), 0x00);

    writeRomBank(mbc, 0x1F);
    EXPECT_EQ(mbc.read(0x4000), 0x1F);
    EXPECT_EQ(mbc.read(0x6000), 0x1F);
}

TEST(GbTama5Test, InternalRamAccessAndPersistence)
{
    qnemu::GbTama5 mbc(makeRomBanks(32),
        std::vector<std::array<uint8_t, qnemu::RamBankSize>>(), 0xFD);

    writeRam(mbc, 0x00, 0xA5);
    writeRam(mbc, 0x1F, 0x3C);
    writeRam(mbc, 0x07, 0x81);

    EXPECT_EQ(readRam(mbc, 0x00), 0xA5);
    EXPECT_EQ(readRam(mbc, 0x1F), 0x3C);
    EXPECT_EQ(readRam(mbc, 0x07), 0x81);
    // Writes above 31 wrap inside the 32-byte RAM.
    writeRam(mbc, 0x20, 0x5A);
    EXPECT_EQ(readRam(mbc, 0x00), 0x5A);

    const std::vector<uint8_t> dump = mbc.dumpRam();
    EXPECT_EQ(dump.size(), qnemu::GbTama5::ramSizeBytes);
    EXPECT_EQ(dump.at(0x00), 0x5A);
    EXPECT_EQ(dump.at(0x1F), 0x3C);

    qnemu::GbTama5 other(makeRomBanks(32),
        std::vector<std::array<uint8_t, qnemu::RamBankSize>>(), 0xFD);
    other.loadRam(dump);
    EXPECT_EQ(other.dumpRam(), dump);
    EXPECT_EQ(readRam(other, 0x07), 0x81);

    other.loadRam({1, 2});
    EXPECT_EQ(readRam(other, 0x00), 0x01);
    EXPECT_EQ(readRam(other, 0x01), 0x02);
    EXPECT_EQ(readRam(other, 0x1F), 0xFF);
}

TEST(GbTama5Test, Tama6MinuteHourCommandsAndTimerGate)
{
    qnemu::GbTama5 mbc(makeRomBanks(32),
        std::vector<std::array<uint8_t, qnemu::RamBankSize>>(), 0xFD);

    // 24-hour mode and BCD values with the tens digit in register 5.
    writeRtc(mbc, 1, 0xA, 1);
    tama6Command(mbc, 0x44, 0x59);
    tama6Command(mbc, 0x45, 0x23);

    tama6Command(mbc, 0x46);
    EXPECT_EQ(tama6ResultLow(mbc), 0x09);
    EXPECT_EQ(tama6ResultHigh(mbc), 0x05);
    tama6Command(mbc, 0x47);
    EXPECT_EQ(tama6ResultLow(mbc), 0x03);
    EXPECT_EQ(tama6ResultHigh(mbc), 0x02);

    writeRtc(mbc, 0, 0x0, 7);
    writeRtc(mbc, 0, 0x1, 4);
    tama6Command(mbc, 0x01);
    EXPECT_EQ(readRtc(mbc, 0, 0x0), 0);
    EXPECT_EQ(readRtc(mbc, 0, 0x1), 0);

    for (uint32_t i = 0; i < qnemu::CpuFrequency; ++i) {
        mbc.step();
    }
    EXPECT_EQ(readRtc(mbc, 0, 0x0), 1);

    tama6Command(mbc, 0x00);
    for (uint32_t i = 0; i < 3 * qnemu::CpuFrequency; ++i) {
        mbc.step();
    }
    EXPECT_EQ(readRtc(mbc, 0, 0x0), 1);
}

TEST(GbTama5Test, RtcPagesMasksAndSharedRegisters)
{
    qnemu::GbTama5 mbc(makeRomBanks(32),
        std::vector<std::array<uint8_t, qnemu::RamBankSize>>(), 0xFD);

    writeRtc(mbc, 0, 0x0, 0xAB);
    writeRtc(mbc, 0, 0x1, 0xFF);
    writeRtc(mbc, 0, 0x5, 0x0F);
    writeRtc(mbc, 0, 0xA, 0x0F);
    EXPECT_EQ(readRtc(mbc, 0, 0x0), 0x0B);
    EXPECT_EQ(readRtc(mbc, 0, 0x1), 0x07);
    EXPECT_EQ(readRtc(mbc, 0, 0x5), 0x03);
    EXPECT_EQ(readRtc(mbc, 0, 0xA), 0x01);

    writeRtc(mbc, 1, 0x0, 0x0F);
    writeRtc(mbc, 1, 0x2, 0x7D);
    writeRtc(mbc, 1, 0xB, 0x0F);
    EXPECT_EQ(readRtc(mbc, 1, 0x0), 0x00);
    EXPECT_EQ(readRtc(mbc, 1, 0x2), 0x0D);
    EXPECT_EQ(readRtc(mbc, 1, 0xB), 0x03);

    writeRtc(mbc, 2, 0x0, 0x0F);
    writeRtc(mbc, 2, 0xC, 0x0A);
    writeRtc(mbc, 3, 0x3, 0x05);
    EXPECT_EQ(readRtc(mbc, 2, 0x0), 0x0F);
    EXPECT_EQ(readRtc(mbc, 2, 0xC), 0x0A);
    EXPECT_EQ(readRtc(mbc, 3, 0x3), 0x05);

    // Shared registers cannot be written transparently; TEST/RESET read zero.
    const uint8_t before = readRtc(mbc, 0, 0xD);
    writeRtc(mbc, 0, 0xD, 0x07);
    writeRtc(mbc, 0, 0xE, 0x0F);
    writeRtc(mbc, 0, 0xF, 0x0F);
    EXPECT_EQ(readRtc(mbc, 0, 0xD), before);
    EXPECT_EQ(readRtc(mbc, 0, 0xE), 0x00);
    EXPECT_EQ(readRtc(mbc, 0, 0xF), 0x00);

    tama6Command(mbc, 0x11);
    EXPECT_EQ(readRtc(mbc, 1, 0xD) & 0x07, 0x05);
    tama6Command(mbc, 0x01);
    EXPECT_EQ(readRtc(mbc, 2, 0xD) & 0x0F, 0x0E);
    tama6Command(mbc, 0x10);
    tama6Command(mbc, 0x00);
    EXPECT_EQ(readRtc(mbc, 3, 0xD) & 0x0F, 0x03);
}

TEST(GbTama5Test, CalendarRolloverAndLeapYears)
{
    qnemu::GbTama5 mbc(makeRomBanks(32),
        std::vector<std::array<uint8_t, qnemu::RamBankSize>>(), 0xFD);

    writeRtc(mbc, 1, 0xA, 1);
    writeRtc(mbc, 1, 0xB, 3);
    setTimerFields(mbc, 5, 31, 12, 99, 23, 59, 59);
    tama6Command(mbc, 0x01);
    setTimerFields(mbc, 5, 31, 12, 99, 23, 59, 59);
    mbc.advanceRtc(1);

    EXPECT_EQ(readRtc(mbc, 0, 0x0), 0);
    EXPECT_EQ(readRtc(mbc, 0, 0x1), 0);
    EXPECT_EQ(readRtc(mbc, 0, 0x2), 0);
    EXPECT_EQ(readRtc(mbc, 0, 0x3), 0);
    EXPECT_EQ(readRtc(mbc, 0, 0x4), 0);
    EXPECT_EQ(readRtc(mbc, 0, 0x5), 0);
    EXPECT_EQ(readRtc(mbc, 0, 0x6), 6);
    EXPECT_EQ(readRtc(mbc, 0, 0x7), 1);
    EXPECT_EQ(readRtc(mbc, 0, 0x8), 0);
    EXPECT_EQ(readRtc(mbc, 0, 0x9), 1);
    EXPECT_EQ(readRtc(mbc, 0, 0xA), 0);
    EXPECT_EQ(readRtc(mbc, 0, 0xB), 0);
    EXPECT_EQ(readRtc(mbc, 0, 0xC), 0);
    EXPECT_EQ(readRtc(mbc, 1, 0xB), 0);

    // 2000 is a leap year while its leap-year bits are zero.
    setTimerFields(mbc, 6, 28, 2, 0, 23, 59, 59);
    mbc.advanceRtc(1);
    EXPECT_EQ(readRtc(mbc, 0, 0x7), 9);
    EXPECT_EQ(readRtc(mbc, 0, 0x8), 2);
    EXPECT_EQ(readRtc(mbc, 0, 0x9), 2);
    EXPECT_EQ(readRtc(mbc, 0, 0xA), 0);

    setTimerFields(mbc, 2, 29, 2, 0, 23, 59, 59);
    mbc.advanceRtc(1);
    EXPECT_EQ(readRtc(mbc, 0, 0x7), 1);
    EXPECT_EQ(readRtc(mbc, 0, 0x8), 0);
    EXPECT_EQ(readRtc(mbc, 0, 0x9), 3);
    EXPECT_EQ(readRtc(mbc, 0, 0xA), 0);

    // The game stores its 1997 epoch as $F0; $F9 rolls over to $20.
    setTimerFields(mbc, 3, 31, 12, 0, 23, 59, 59);
    writeRtc(mbc, 0, 0xC, 0xF);
    mbc.advanceRtc(1);
    EXPECT_EQ(readRtc(mbc, 0, 0xB), 1);
    EXPECT_EQ(readRtc(mbc, 0, 0xC), 0xF);

    setTimerFields(mbc, 3, 31, 12, 9, 23, 59, 59);
    writeRtc(mbc, 0, 0xC, 0xF);
    mbc.advanceRtc(1);
    EXPECT_EQ(readRtc(mbc, 0, 0xB), 0);
    EXPECT_EQ(readRtc(mbc, 0, 0xC), 2);
}

TEST(GbTama5Test, TwelveHourClockTransitions)
{
    qnemu::GbTama5 mbc(makeRomBanks(32),
        std::vector<std::array<uint8_t, qnemu::RamBankSize>>(), 0xFD);

    // 12-hour mode: the high bit of the hour-tens digit marks PM.
    writeRtc(mbc, 1, 0xA, 0);
    setTimerFields(mbc, 1, 10, 5, 24, 12, 59, 59);
    writeRtc(mbc, 0, 0x5, 0x3);
    tama6Command(mbc, 0x01);
    setTimerFields(mbc, 1, 10, 5, 24, 12, 59, 59);
    writeRtc(mbc, 0, 0x5, 0x3);
    mbc.advanceRtc(1);
    EXPECT_EQ(readRtc(mbc, 0, 0x4), 1);
    EXPECT_EQ(readRtc(mbc, 0, 0x5), 2);
    EXPECT_EQ(readRtc(mbc, 0, 0x7), 0);
    EXPECT_EQ(readRtc(mbc, 0, 0x8), 1);

    // 11:59:59 AM -> 12:00:00 PM keeps the date and sets the PM bit.
    setTimerFields(mbc, 1, 10, 5, 24, 11, 59, 59);
    mbc.advanceRtc(1);
    EXPECT_EQ(readRtc(mbc, 0, 0x4), 2);
    EXPECT_EQ(readRtc(mbc, 0, 0x5), 3);
    EXPECT_EQ(readRtc(mbc, 0, 0x7), 0);
    EXPECT_EQ(readRtc(mbc, 0, 0x8), 1);

    // 11:59:59 PM -> 12:00:00 AM advances the date and clears the PM bit.
    setTimerFields(mbc, 2, 20, 5, 24, 11, 59, 59);
    writeRtc(mbc, 0, 0x5, 0x3);
    mbc.advanceRtc(1);
    EXPECT_EQ(readRtc(mbc, 0, 0x4), 2);
    EXPECT_EQ(readRtc(mbc, 0, 0x5), 1);
    EXPECT_EQ(readRtc(mbc, 0, 0x7), 1);
}

TEST(GbTama5Test, RtcPersistenceAndAdvance)
{
    qnemu::GbTama5 mbc(makeRomBanks(32),
        std::vector<std::array<uint8_t, qnemu::RamBankSize>>(), 0xFD);

    writeRtc(mbc, 1, 0xA, 1);
    writeRtc(mbc, 1, 0xB, 0);
    setTimerFields(mbc, 4, 28, 2, 24, 12, 30, 15);
    tama6Command(mbc, 0x01);
    setTimerFields(mbc, 4, 28, 2, 24, 12, 30, 15);
    writeRtc(mbc, 2, 0x4, 0x09);

    const std::vector<uint8_t> payload = mbc.dumpRtc();
    EXPECT_EQ(payload.size(), qnemu::GbTama5::rtcPayloadSize);

    qnemu::GbTama5 other(makeRomBanks(32),
        std::vector<std::array<uint8_t, qnemu::RamBankSize>>(), 0xFD);
    other.loadRtc(payload);
    EXPECT_EQ(other.dumpRtc(), payload);
    EXPECT_EQ(readRtc(other, 0, 0x2), 0);
    EXPECT_EQ(readRtc(other, 0, 0x3), 3);
    EXPECT_EQ(readRtc(other, 0, 0x4), 2);
    EXPECT_EQ(readRtc(other, 0, 0x5), 1);
    EXPECT_EQ(readRtc(other, 1, 0xA), 1);
    EXPECT_EQ(readRtc(other, 2, 0x4), 9);

    other.advanceRtc(3600);
    EXPECT_EQ(readRtc(other, 0, 0x4), 3);
    EXPECT_EQ(readRtc(other, 0, 0x5), 1);
    EXPECT_EQ(readRtc(other, 0, 0x2), 0);
    EXPECT_EQ(readRtc(other, 0, 0x3), 3);

    const std::vector<uint8_t> beforeShortLoad = other.dumpRtc();
    other.loadRtc({1, 2, 3});
    EXPECT_EQ(other.dumpRtc(), beforeShortLoad);

    // A stopped timer does not advance when wall time is applied.
    tama6Command(other, 0x00);
    const std::vector<uint8_t> stopped = other.dumpRtc();
    qnemu::GbTama5 third(makeRomBanks(32),
        std::vector<std::array<uint8_t, qnemu::RamBankSize>>(), 0xFD);
    third.loadRtc(stopped);
    third.advanceRtc(7200);
    EXPECT_EQ(third.dumpRtc(), stopped);

    other.reset();
    EXPECT_EQ(readRtc(other, 0, 0x2), 0);
    EXPECT_EQ(readRtc(other, 0, 0x4), 0);
    EXPECT_EQ(readRtc(other, 1, 0xA), 0);
}

}  // namespace qnemuTest
