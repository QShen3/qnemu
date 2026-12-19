/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "qnemu/gb/cartridge/mbc/GbMmm01.h"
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

TEST(GbMmm01Test, UnmappedModeMapsLast32KiB)
{
    qnemu::GbMmm01 mbc(makeRomBanks(8), makeRamBanks(1), 0x0B);

    EXPECT_EQ(mbc.read(0x0000), 6);
    EXPECT_EQ(mbc.read(0x3FFF), 6);
    EXPECT_EQ(mbc.read(0x4000), 7);
    EXPECT_EQ(mbc.read(0x7FFF), 7);

    // Bank registers do not affect the menu mapping until Mapping Enable is set.
    mbc.write(qnemu::GbMmm01::romBankNumberAddress, 0x20);
    mbc.write(qnemu::GbMmm01::bankingModeSelectAddress, 0x20);
    EXPECT_EQ(mbc.read(0x0000), 6);
    EXPECT_EQ(mbc.read(0x4000), 7);

    EXPECT_EQ(mbc.read(qnemu::GbMmm01::externalRamStart), 0xFF);
}

TEST(GbMmm01Test, MappedRomMaskAndBankZeroRemap)
{
    qnemu::GbMmm01 mbc(makeRomBanks(32), makeRamBanks(4), 0x0D);

    // Setup order used by released menus: ROM bank, mode/mask, then mapping.
    mbc.write(qnemu::GbMmm01::romBankNumberAddress, 0x10);
    mbc.write(qnemu::GbMmm01::bankingModeSelectAddress, 0x20);  // mask = 0x10
    mbc.write(qnemu::GbMmm01::ramEnableAddress, 0x40);

    // ROM0 shows the game-select bit; ROM1 remaps game bank 0 to bank 1.
    EXPECT_EQ(mbc.read(0x0000), 0x10);
    EXPECT_EQ(mbc.read(0x4000), 0x11);

    // The masked bit cannot be changed by the contained game.
    mbc.write(qnemu::GbMmm01::romBankNumberAddress, 0x11);
    EXPECT_EQ(mbc.read(0x0000), 0x10);
    EXPECT_EQ(mbc.read(0x4000), 0x11);

    mbc.write(qnemu::GbMmm01::romBankNumberAddress, 0x0F);
    EXPECT_EQ(mbc.read(0x0000), 0x10);
    EXPECT_EQ(mbc.read(0x4000), 0x1F);

    mbc.write(qnemu::GbMmm01::romBankNumberAddress, 0x00);
    EXPECT_EQ(mbc.read(0x0000), 0x10);
    EXPECT_EQ(mbc.read(0x4000), 0x11);

    // Extended bits are frozen after entering mapped mode.
    mbc.write(qnemu::GbMmm01::bankingModeSelectAddress, 0x40);
    EXPECT_EQ(mbc.read(0x0000), 0x10);
    EXPECT_EQ(mbc.read(0x4000), 0x11);
}

TEST(GbMmm01Test, MappedGameSelectMidAndHighBits)
{
    qnemu::GbMmm01 mbc(makeRomBanks(256), makeRamBanks(1), 0x0B);

    mbc.write(qnemu::GbMmm01::romBankNumberAddress, 0x40);  // ROM Bank Mid = 2
    mbc.write(qnemu::GbMmm01::ramBankNumberAddress, 0x10);  // ROM Bank High = 1
    mbc.write(qnemu::GbMmm01::ramEnableAddress, 0x40);

    EXPECT_EQ(mbc.read(0x0000), 0xC0);
    EXPECT_EQ(mbc.read(0x4000), 0xC1);

    // Mid/High bits are no longer writable in mapped mode.
    mbc.write(qnemu::GbMmm01::romBankNumberAddress, 0x80);
    mbc.write(qnemu::GbMmm01::ramBankNumberAddress, 0x20);
    EXPECT_EQ(mbc.read(0x0000), 0xC0);
    EXPECT_EQ(mbc.read(0x4000), 0xC1);
}

TEST(GbMmm01Test, RamBankingMaskAndMode)
{
    qnemu::GbMmm01 mbc(makeRomBanks(8), makeRamBanks(4), 0x0D);

    mbc.write(qnemu::GbMmm01::ramBankNumberAddress, 0x02);  // RAM Bank Low = 2
    mbc.write(qnemu::GbMmm01::ramEnableAddress, 0x20);      // RAM mask = 2
    mbc.write(qnemu::GbMmm01::ramEnableAddress, 0x60);      // mask = 2 + mapping enable
    mbc.write(qnemu::GbMmm01::ramEnableAddress, 0x0A);      // enable RAM
    mbc.write(qnemu::GbMmm01::bankingModeSelectAddress, 0x01);  // mode 1

    EXPECT_EQ(mbc.read(qnemu::GbMmm01::externalRamStart), 0x00);
    mbc.write(qnemu::GbMmm01::externalRamStart, 0x22);  // bank 2

    // Bit 1 of RAM Bank Low is locked; bit 0 remains writable.
    mbc.write(qnemu::GbMmm01::ramBankNumberAddress, 0x01);
    mbc.write(qnemu::GbMmm01::externalRamStart, 0x33);  // bank 3
    EXPECT_EQ(mbc.read(qnemu::GbMmm01::externalRamStart), 0x33);

    // Mode 0 uses the masked RAM Bank Low, so it falls back to bank 2.
    mbc.write(qnemu::GbMmm01::bankingModeSelectAddress, 0x00);
    EXPECT_EQ(mbc.read(qnemu::GbMmm01::externalRamStart), 0x22);

    mbc.write(qnemu::GbMmm01::bankingModeSelectAddress, 0x01);
    EXPECT_EQ(mbc.read(qnemu::GbMmm01::externalRamStart), 0x33);

    // RAM enable only looks at the low nibble and still works when mapped.
    mbc.write(qnemu::GbMmm01::ramEnableAddress, 0x00);
    EXPECT_EQ(mbc.read(qnemu::GbMmm01::externalRamStart), 0xFF);
    mbc.write(qnemu::GbMmm01::externalRamStart, 0x44);
    mbc.write(qnemu::GbMmm01::ramEnableAddress, 0x0A);
    EXPECT_EQ(mbc.read(qnemu::GbMmm01::externalRamStart), 0x33);
}

TEST(GbMmm01Test, ModeWriteLock)
{
    qnemu::GbMmm01 mbc(makeRomBanks(8), makeRamBanks(4), 0x0C);

    mbc.write(qnemu::GbMmm01::ramBankNumberAddress, 0x42);  // lock + RAM Bank Low = 2
    mbc.write(qnemu::GbMmm01::bankingModeSelectAddress, 0x01);  // ignored by lock
    mbc.write(qnemu::GbMmm01::ramEnableAddress, 0x40);
    mbc.write(qnemu::GbMmm01::ramEnableAddress, 0x0A);
    mbc.write(qnemu::GbMmm01::externalRamStart, 0x11);

    // The attempted mode switch must not have taken effect: still bank 0.
    mbc.write(qnemu::GbMmm01::bankingModeSelectAddress, 0x01);
    EXPECT_EQ(mbc.read(qnemu::GbMmm01::externalRamStart), 0x11);
}

TEST(GbMmm01Test, MultiplexRomAndRamBanking)
{
    qnemu::GbMmm01 mbc(makeRomBanks(128), makeRamBanks(8), 0x0D);

    mbc.write(qnemu::GbMmm01::romBankNumberAddress, 0x20);  // ROM Bank Mid = 1
    // RAM Bank Low = 2, RAM Bank High = 1 (used as ROM bank bits in multiplex).
    mbc.write(qnemu::GbMmm01::ramBankNumberAddress, 0x06);
    mbc.write(qnemu::GbMmm01::bankingModeSelectAddress, 0x40);  // multiplex on
    mbc.write(qnemu::GbMmm01::ramEnableAddress, 0x60);  // RAM mask = 2 + mapping
    mbc.write(qnemu::GbMmm01::ramEnableAddress, 0x0A);

    // Mode 0: ROM0 uses masked RAM Bank Low (2 << 5), ROM1 uses it complete.
    EXPECT_EQ(mbc.read(0x0000), 64);
    EXPECT_EQ(mbc.read(0x4000), 65);

    // Bit 0 is unlocked and can be written; bit 1 stays locked.
    mbc.write(qnemu::GbMmm01::ramBankNumberAddress, 0x01);
    mbc.write(qnemu::GbMmm01::bankingModeSelectAddress, 0x01);  // mode 1
    EXPECT_EQ(mbc.read(0x0000), 96);
    EXPECT_EQ(mbc.read(0x4000), 97);

    mbc.write(qnemu::GbMmm01::bankingModeSelectAddress, 0x00);  // mode 0
    EXPECT_EQ(mbc.read(0x0000), 64);
    EXPECT_EQ(mbc.read(0x4000), 97);

    // Multiplex RAM banking uses ROM Bank Mid and RAM Bank High.
    mbc.write(qnemu::GbMmm01::externalRamStart, 0xAA);  // bank (1 << 2) | 1 = 5
    const std::vector<uint8_t> dump = mbc.dumpRam();
    EXPECT_EQ(dump.at(5 * qnemu::RamBankSize), 0xAA);
}

TEST(GbMmm01Test, SaveRamAndBatteryFlag)
{
    auto romBanks = makeRomBanks(8);
    std::vector<std::array<uint8_t, qnemu::RamBankSize>> ramBanks(4);
    for (std::size_t bank = 0; bank < ramBanks.size(); ++bank) {
        ramBanks.at(bank).fill(static_cast<uint8_t>(bank + 1));
    }

    qnemu::GbMmm01 withBattery(std::move(romBanks), std::move(ramBanks), 0x0D);
    EXPECT_TRUE(withBattery.hasBattery());
    const std::vector<uint8_t> dump = withBattery.dumpRam();
    EXPECT_EQ(dump.size(), 4 * qnemu::RamBankSize);
    EXPECT_EQ(dump.at(0), 1);
    EXPECT_EQ(dump.at(qnemu::RamBankSize), 2);

    qnemu::GbMmm01 other(makeRomBanks(8), makeRamBanks(4), 0x0D);
    other.loadRam(dump);
    EXPECT_EQ(other.dumpRam(), dump);

    qnemu::GbMmm01 noBattery(makeRomBanks(8), makeRamBanks(4), 0x0C);
    EXPECT_FALSE(noBattery.hasBattery());
    qnemu::GbMmm01 noRam(makeRomBanks(8), makeRamBanks(0), 0x0B);
    EXPECT_FALSE(noRam.hasBattery());
    EXPECT_EQ(noRam.ramSize(), 0);
}

TEST(GbMmm01Test, ResetReturnsToUnmappedMode)
{
    qnemu::GbMmm01 mbc(makeRomBanks(8), makeRamBanks(1), 0x0D);
    mbc.write(qnemu::GbMmm01::romBankNumberAddress, 0x02);
    mbc.write(qnemu::GbMmm01::ramEnableAddress, 0x4A);
    EXPECT_EQ(mbc.read(0x0000), 0x00);
    EXPECT_EQ(mbc.read(0x4000), 0x02);

    mbc.reset();
    EXPECT_EQ(mbc.read(0x0000), 6);
    EXPECT_EQ(mbc.read(0x4000), 7);
    EXPECT_EQ(mbc.read(qnemu::GbMmm01::externalRamStart), 0xFF);
}

}  // namespace qnemuTest
