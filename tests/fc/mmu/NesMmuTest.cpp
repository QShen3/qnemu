/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <cstdint>
#include <memory>
#include <vector>

#include <gtest/gtest.h>

#include "qnemu/fc/FcRegion.h"
#include "qnemu/fc/apu/NesApu.h"
#include "qnemu/fc/cartridge/NesCartridge.h"
#include "qnemu/fc/io/NesController.h"
#include "qnemu/fc/mmu/NesMmu.h"
#include "qnemu/fc/ppu/NesPpu.h"
#include "tests/fc/FcTestUtils.h"

namespace qnemuTest
{

namespace
{

struct MmuFixture
{
    explicit MmuFixture(qnemu::FcRegion region = qnemu::FcRegion::ntsc)
    {
        cartridge.load(makeNromImage(2, 0, 0x01));
        ppu = std::make_unique<qnemu::NesPpu>(nullptr, cartridge);
        mmu = std::make_unique<qnemu::NesMmu>(*ppu, apu, cartridge,
            controller1, controller2, region);
        mmu->reset();
    }

    qnemu::NesCartridge cartridge;
    qnemu::NesApu apu;
    qnemu::NesController controller1;
    qnemu::NesController controller2;
    std::unique_ptr<qnemu::NesPpu> ppu;
    std::unique_ptr<qnemu::NesMmu> mmu;
};

}  // namespace

TEST(NesMmuTest, MirrorsRamPpuRegistersAndKeepsOpenBus)
{
    MmuFixture fixture;
    auto& mmu = *fixture.mmu;

    // $0000-$1FFF is 2 KiB mirrored four times.
    mmu.write(0x0005, 0x12);
    EXPECT_EQ(mmu.read(0x0805), 0x12);
    EXPECT_EQ(mmu.read(0x1005), 0x12);
    EXPECT_EQ(mmu.read(0x1805), 0x12);
    mmu.write(0x1FFD, 0x34);
    EXPECT_EQ(mmu.read(0x07FD), 0x34);

    // $2000-$3FFF mirrors the eight PPU registers every 8 bytes.
    mmu.write(0x2006, 0x00);
    mmu.write(0x2006, 0x10);
    mmu.write(0x2007, 0xAB);
    mmu.write(0x3006, 0x00);
    mmu.write(0x3006, 0x10);
    EXPECT_EQ(mmu.read(0x3007), 0x00);  // buffered read, stale value
    EXPECT_EQ(mmu.read(0x2007), 0xAB);

    // Writes to PRG-ROM still drive the data bus; open-bus reads keep it.
    mmu.write(0x8000, 0x5A);
    EXPECT_EQ(mmu.read(0x4018), 0x5A);
    EXPECT_EQ(mmu.read(0x4020), 0x5A);
    EXPECT_EQ(mmu.read(0x5FFF), 0x5A);

    // PRG-RAM and PRG-ROM go through the mapper.
    mmu.write(0x6000, 0x77);
    EXPECT_EQ(mmu.read(0x6000), 0x77);
    EXPECT_EQ(mmu.read(0xC000), 0x00);
}

TEST(NesMmuTest, ReadsControllerSequenceAndPreservesOpenBusBits)
{
    MmuFixture fixture;
    auto& mmu = *fixture.mmu;

    fixture.controller1.setButtonState(qnemu::InputButton::a, true);
    fixture.controller1.setButtonState(qnemu::InputButton::right, true);
    fixture.controller2.setButtonState(qnemu::InputButton::b, true);

    mmu.write(0x4016, 0x01);
    mmu.write(0x4016, 0x00);

    std::vector<uint8_t> player1;
    for (int index = 0; index < 9; ++index) {
        player1.push_back(static_cast<uint8_t>(mmu.read(0x4016) & 0x01));
    }
    const std::vector<uint8_t> expected = {1, 0, 0, 0, 0, 0, 0, 1, 1};
    EXPECT_EQ(player1, expected);

    // Player 2 reads B as its second bit.
    std::vector<uint8_t> player2;
    for (int index = 0; index < 3; ++index) {
        player2.push_back(static_cast<uint8_t>(mmu.read(0x4017) & 0x01));
    }
    const std::vector<uint8_t> expectedPlayer2 = {0, 1, 0};
    EXPECT_EQ(player2, expectedPlayer2);

    // Upper seven bits come from the CPU open bus; the port is past its
    // eighth bit, so the controller now returns 1.
    mmu.write(0x8000, 0x5A);
    const uint8_t value = mmu.read(0x4016);
    EXPECT_EQ(value & 0xFE, 0x5A);
    EXPECT_EQ(value & 0x01, 0x01);
}

TEST(NesMmuTest, OamDmaCopiesPageAndStalls513Or514Cycles)
{
    MmuFixture fixture;
    auto& mmu = *fixture.mmu;
    mmu.write(0x2003, 0x00);
    for (int index = 0; index < 256; ++index) {
        mmu.write(static_cast<uint16_t>(0x0300 + index),
            static_cast<uint8_t>(index ^ 0xA5));
    }

    mmu.write(0x4014, 0x03);
    ASSERT_TRUE(mmu.isStalled());
    EXPECT_FALSE(mmu.isStalled() == false);
    const uint64_t startCycle = mmu.cpuCycles();
    const int expectedCycles = 513 + static_cast<int>(startCycle & 0x01U);
    EXPECT_EQ(mmu.dmaCyclesRemaining(), expectedCycles);

    int ticks = 0;
    while (mmu.isStalled() && ticks < 1000) {
        mmu.tick();
        ++ticks;
    }
    EXPECT_EQ(ticks, expectedCycles);
    EXPECT_FALSE(mmu.isStalled());
    EXPECT_EQ(mmu.cpuCycles() - startCycle, static_cast<uint64_t>(expectedCycles));

    for (int index = 0; index < 256; ++index) {
        EXPECT_EQ(fixture.ppu->oamByte(static_cast<uint8_t>(index)),
            static_cast<uint8_t>(index ^ 0xA5));
    }
    EXPECT_EQ(fixture.ppu->oamAddress(), 0x00);
}

TEST(NesMmuTest, PalAdvancesSixteenPpuDotsEveryFiveCpuCycles)
{
    MmuFixture palFixture(qnemu::FcRegion::pal);
    auto& pal = *palFixture.mmu;
    for (int index = 0; index < 5; ++index) {
        pal.tick();
    }
    EXPECT_EQ(palFixture.ppu->scanline(), 0);
    EXPECT_EQ(palFixture.ppu->dot(), 16);

    MmuFixture ntscFixture(qnemu::FcRegion::ntsc);
    auto& ntsc = *ntscFixture.mmu;
    for (int index = 0; index < 5; ++index) {
        ntsc.tick();
    }
    EXPECT_EQ(ntscFixture.ppu->dot(), 15);
}

}  // namespace qnemuTest
