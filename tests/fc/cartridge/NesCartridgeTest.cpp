/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <cstdint>
#include <stdexcept>
#include <vector>

#include <gtest/gtest.h>

#include "qnemu/fc/cartridge/NesCartridge.h"
#include "tests/fc/FcTestUtils.h"

namespace qnemuTest
{

TEST(NesCartridgeTest, LoadsNromWithMirroredPrgAndChrRom)
{
    std::vector<uint8_t> image = makeNromImage(1, 1, 0x01);  // vertical mirroring
    image[16 + 0x0123] = 0x5A;
    image[16 + 16384 + 0x0010] = 0x77;

    qnemu::NesCartridge cartridge;
    cartridge.load(image);
    ASSERT_TRUE(cartridge.loaded());
    EXPECT_EQ(cartridge.mapperNumber(), 0);
    EXPECT_EQ(cartridge.header().mapper, 0);
    EXPECT_FALSE(cartridge.hasBattery());
    EXPECT_GE(cartridge.ramSize(), 8192U);

    // 16 KiB PRG-ROM mirrors through the whole $8000-$FFFF window.
    EXPECT_EQ(cartridge.prgRead(0x8123), 0x5A);
    EXPECT_EQ(cartridge.prgRead(0xC123), 0x5A);

    // CHR-ROM ignores writes.
    EXPECT_EQ(cartridge.chrRead(0x0010), 0x77);
    cartridge.chrWrite(0x0010, 0x99);
    EXPECT_EQ(cartridge.chrRead(0x0010), 0x77);

    // Vertical mirroring: $2000 mirrors $2800, $2400 mirrors $2C00.
    cartridge.nametableWrite(0x2000, 0x11);
    cartridge.nametableWrite(0x2800, 0x22);
    EXPECT_EQ(cartridge.nametableRead(0x2000), 0x22);
    cartridge.nametableWrite(0x2400, 0x33);
    EXPECT_EQ(cartridge.nametableRead(0x2C00), 0x33);
    EXPECT_EQ(cartridge.nametableRead(0x2000), 0x22);

    // PRG-RAM at $6000-$7FFF.
    cartridge.prgWrite(0x6000, 0xAB);
    EXPECT_EQ(cartridge.prgRead(0x6000), 0xAB);
    EXPECT_EQ(cartridge.prgRead(0x7FFF), 0x00);
}

TEST(NesCartridgeTest, Loads32kPrgChrRamBatteryAndFourScreen)
{
    std::vector<uint8_t> image = makeNromImage(2, 0, 0x0A);  // battery + four-screen
    image[16] = 0x12;
    image[16 + 0x7FFF] = 0x34;

    qnemu::NesCartridge cartridge;
    cartridge.load(image);
    EXPECT_EQ(cartridge.prgRead(0x8000), 0x12);
    EXPECT_EQ(cartridge.prgRead(0xFFFF), 0x34);
    EXPECT_TRUE(cartridge.hasBattery());

    // No CHR-ROM means writable CHR-RAM.
    cartridge.chrWrite(0x1234, 0x42);
    EXPECT_EQ(cartridge.chrRead(0x1234), 0x42);

    // Four-screen mirroring gives four independent nametables.
    cartridge.nametableWrite(0x2000, 0x01);
    cartridge.nametableWrite(0x2400, 0x02);
    cartridge.nametableWrite(0x2800, 0x03);
    cartridge.nametableWrite(0x2C00, 0x04);
    EXPECT_EQ(cartridge.nametableRead(0x2000), 0x01);
    EXPECT_EQ(cartridge.nametableRead(0x2400), 0x02);
    EXPECT_EQ(cartridge.nametableRead(0x2800), 0x03);
    EXPECT_EQ(cartridge.nametableRead(0x2C00), 0x04);

    // Battery-backed PRG-RAM round-trips through SaveTarget.
    cartridge.prgWrite(0x6000, 0x55);
    cartridge.prgWrite(0x7FFF, 0xAA);
    const std::vector<uint8_t> dumped = cartridge.dumpRam();
    ASSERT_EQ(dumped.size(), cartridge.ramSize());
    cartridge.prgWrite(0x6000, 0x00);
    cartridge.prgWrite(0x7FFF, 0x00);
    cartridge.loadRam(dumped);
    EXPECT_EQ(cartridge.prgRead(0x6000), 0x55);
    EXPECT_EQ(cartridge.prgRead(0x7FFF), 0xAA);
}

TEST(NesCartridgeTest, HorizontalMirroringAndLoadedFlag)
{
    qnemu::NesCartridge cartridge;
    EXPECT_FALSE(cartridge.loaded());
    EXPECT_EQ(cartridge.prgRead(0x8000), 0xFF);

    std::vector<uint8_t> image = makeNromImage(1, 1, 0x00);  // horizontal
    cartridge.load(image);
    cartridge.nametableWrite(0x2000, 0x11);
    cartridge.nametableWrite(0x2400, 0x22);
    EXPECT_EQ(cartridge.nametableRead(0x2000), 0x22);  // $2000 = $2400
    cartridge.nametableWrite(0x2800, 0x33);
    EXPECT_EQ(cartridge.nametableRead(0x2C00), 0x33);  // $2800 = $2C00
}

TEST(NesCartridgeTest, RejectsUnsupportedMapperAndTruncatedImage)
{
    {
        std::vector<uint8_t> image = makeNromImage(1, 1, 0x10);  // mapper 1
        qnemu::NesCartridge cartridge;
        EXPECT_THROW(cartridge.load(image), std::runtime_error);
        EXPECT_FALSE(cartridge.loaded());
    }
    {
        std::vector<uint8_t> image = makeNromImage(1, 0);
        image.pop_back();
        qnemu::NesCartridge cartridge;
        EXPECT_THROW(cartridge.load(image), std::runtime_error);
    }
    {
        std::vector<uint8_t> image = makeNromImage(1, 0);
        image[0] = 0x00;
        qnemu::NesCartridge cartridge;
        EXPECT_THROW(cartridge.load(image), std::runtime_error);
    }
}

}  // namespace qnemuTest
