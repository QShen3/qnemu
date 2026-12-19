/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "qnemu/gb/cartridge/mbc/GbM161.h"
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

std::vector<std::array<uint8_t, qnemu::RamBankSize>> makeRamBanks(std::size_t count)
{
    return std::vector<std::array<uint8_t, qnemu::RamBankSize>>(count);
}

}  // namespace

TEST(GbM161Test, BootsWithFirst32KiBBank)
{
    qnemu::GbM161 mbc(makeRomBanks(16), makeRamBanks(0), 0x10);

    EXPECT_EQ(mbc.read(0x0000), 0);
    EXPECT_EQ(mbc.read(0x3FFF), 0);
    EXPECT_EQ(mbc.read(0x4000), 1);
    EXPECT_EQ(mbc.read(0x7FFF), 1);
}

TEST(GbM161Test, FirstWriteSwitchesWhole32KiBBankAndLocks)
{
    qnemu::GbM161 mbc(makeRomBanks(16), makeRamBanks(0), 0x10);

    mbc.write(0x2000, 0x05);
    EXPECT_EQ(mbc.read(0x0000), 10);
    EXPECT_EQ(mbc.read(0x3FFF), 10);
    EXPECT_EQ(mbc.read(0x4000), 11);
    EXPECT_EQ(mbc.read(0x7FFF), 11);

    // Only one bankswitch is allowed until reset.
    mbc.write(0x0000, 0x02);
    mbc.write(0x7FFF, 0x07);
    EXPECT_EQ(mbc.read(0x0000), 10);
    EXPECT_EQ(mbc.read(0x4000), 11);
}

TEST(GbM161Test, HighDataBitsAreIgnored)
{
    qnemu::GbM161 mbc(makeRomBanks(16), makeRamBanks(0), 0x10);

    mbc.write(0x1234, 0xFB);  // Low three bits select bank 3.
    EXPECT_EQ(mbc.read(0x0000), 6);
    EXPECT_EQ(mbc.read(0x4000), 7);
}

TEST(GbM161Test, WritingZeroStillLocksRegister)
{
    qnemu::GbM161 mbc(makeRomBanks(16), makeRamBanks(0), 0x10);

    mbc.write(0x0000, 0x00);
    mbc.write(0x2000, 0x04);
    EXPECT_EQ(mbc.read(0x0000), 0);
    EXPECT_EQ(mbc.read(0x4000), 1);
}

TEST(GbM161Test, RamAccessDoesNotTriggerLatch)
{
    qnemu::GbM161 mbc(makeRomBanks(16), makeRamBanks(1), 0x10);

    mbc.write(qnemu::ExternalRamStart, 0x02);
    mbc.write(0x2000, 0x01);
    EXPECT_EQ(mbc.read(0x0000), 2);
    EXPECT_EQ(mbc.read(0x4000), 3);

    EXPECT_EQ(mbc.read(qnemu::ExternalRamStart), 0xFF);
    EXPECT_FALSE(mbc.hasBattery());
    EXPECT_EQ(mbc.ramSize(), 0);
    EXPECT_TRUE(mbc.dumpRam().empty());
}

TEST(GbM161Test, SmallerRomsMirrorSelected32KiBBank)
{
    qnemu::GbM161 mbc(makeRomBanks(4), makeRamBanks(0), 0x10);

    mbc.write(0x0000, 0x05);  // 64 KiB has two 32 KiB banks: 5 % 2 = 1.
    EXPECT_EQ(mbc.read(0x0000), 2);
    EXPECT_EQ(mbc.read(0x4000), 3);
}

TEST(GbM161Test, EmptyRomReturnsOpenBus)
{
    qnemu::GbM161 mbc(makeRomBanks(0), makeRamBanks(0), 0x10);

    EXPECT_EQ(mbc.read(0x0000), 0xFF);
    EXPECT_EQ(mbc.read(0x7FFF), 0xFF);
}

TEST(GbM161Test, ResetUnlocksMapper)
{
    qnemu::GbM161 mbc(makeRomBanks(16), makeRamBanks(0), 0x10);

    mbc.write(0x2000, 0x03);
    EXPECT_EQ(mbc.read(0x0000), 6);

    mbc.reset();
    EXPECT_EQ(mbc.read(0x0000), 0);
    EXPECT_EQ(mbc.read(0x4000), 1);

    mbc.write(0x2000, 0x02);
    EXPECT_EQ(mbc.read(0x0000), 4);
}

}  // namespace qnemuTest
