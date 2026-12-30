/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <cstdint>
#include <memory>
#include <vector>

#include <gtest/gtest.h>

#include "qnemu/fc/FcRegion.h"
#include "qnemu/fc/cartridge/NesCartridge.h"
#include "qnemu/fc/ppu/NesPalette.h"
#include "qnemu/fc/ppu/NesPpu.h"
#include "tests/fc/FcTestUtils.h"

namespace qnemuTest
{

namespace
{

struct PpuFixture
{
    explicit PpuFixture(uint8_t chrBanks = 0, uint8_t flags6 = 0)
    {
        cartridge.load(makeNromImage(1, chrBanks, flags6));
        ppu = std::make_unique<qnemu::NesPpu>(nullptr, cartridge);
        ppu->reset();
    }

    void setVramAddress(uint16_t address)
    {
        ppu->writeRegister(6, static_cast<uint8_t>(address >> 8));
        ppu->writeRegister(6, static_cast<uint8_t>(address & 0xFF));
    }

    void writeVram(uint16_t address, uint8_t value)
    {
        setVramAddress(address);
        ppu->writeRegister(7, value);
    }

    void writePalette(uint8_t index, uint8_t color)
    {
        writeVram(static_cast<uint16_t>(0x3F00U | index), color);
    }

    void runFrames(int frames)
    {
        const int lineCount = ppu->region() == qnemu::FcRegion::pal ? 312 : 262;
        const uint64_t budget = static_cast<uint64_t>(frames + 2) * 341U
            * static_cast<uint64_t>(lineCount);
        uint64_t stepped = 0;
        while (static_cast<int>(ppu->frameCount()) < frames && stepped < budget) {
            ppu->stepDots(1000);
            stepped += 1000;
        }
    }

    qnemu::NesCartridge cartridge;
    std::unique_ptr<qnemu::NesPpu> ppu;
};

TEST(NesPpuTest, RegistersLoopyPaletteAndOam)
{
    PpuFixture fixture(0);
    auto& ppu = *fixture.ppu;

    // $2006 / $2007 buffered reads and increment-by-1.
    fixture.setVramAddress(0x0010);
    ppu.writeRegister(7, 0xAB);
    fixture.setVramAddress(0x0010);
    EXPECT_EQ(ppu.readRegister(7), 0x00);  // stale buffer
    EXPECT_EQ(ppu.readRegister(7), 0xAB);
    EXPECT_EQ(ppu.readRegister(7), 0x00);  // next byte is still zero

    // Increment-by-32 mode.
    ppu.writeRegister(0, 0x04);
    fixture.setVramAddress(0x0000);
    ppu.writeRegister(7, 0x11);
    ppu.writeRegister(7, 0x22);
    EXPECT_EQ(fixture.cartridge.chrRead(0x0000), 0x11);
    EXPECT_EQ(fixture.cartridge.chrRead(0x0020), 0x22);
    ppu.writeRegister(0, 0x00);

    // Palette mirroring $3F10 -> $3F00.
    fixture.writePalette(0x10, 0x0F);
    EXPECT_EQ(ppu.paletteByte(0x00), 0x0F);
    fixture.writePalette(0x00, 0x22);
    EXPECT_EQ(ppu.paletteByte(0x10), 0x22);
    // Only $3F10/$3F14/$3F18/$3F1C mirror the background entries.
    fixture.writePalette(0x04, 0x15);
    EXPECT_EQ(ppu.paletteByte(0x14), 0x15);
    fixture.writePalette(0x01, 0x15);
    EXPECT_EQ(ppu.paletteByte(0x11), 0x00);

    // OAM unimplemented attribute bits read back as zero.
    ppu.writeRegister(3, 0x02);
    ppu.writeRegister(4, 0xFF);
    EXPECT_EQ(ppu.oamAddress(), 0x03);
    ppu.writeRegister(3, 0x02);
    EXPECT_EQ(ppu.readRegister(4), 0xE3);

    // $2002 resets the write toggle and clears vblank.
    ppu.writeRegister(5, 0x10);
    EXPECT_TRUE(ppu.writeToggle());
    fixture.setVramAddress(0x2000);
    ppu.writeRegister(5, 0x20);
    EXPECT_FALSE(ppu.writeToggle());
    ppu.readRegister(2);
    EXPECT_FALSE(ppu.writeToggle());
}

TEST(NesPpuTest, LoopyScrollRegistersAndCoarseIncrement)
{
    PpuFixture fixture(0);
    auto& ppu = *fixture.ppu;

    // PPUCTRL nametable bits write t bits 10-11.
    ppu.writeRegister(0, 0x03);
    EXPECT_EQ(ppu.temporaryAddress() & 0x0C00, 0x0C00);
    ppu.writeRegister(0, 0x00);
    EXPECT_EQ(ppu.temporaryAddress() & 0x0C00, 0x0000);

    // First $2005 write: fine X and coarse X into t.
    ppu.writeRegister(5, 0x7D);  // coarse X = 15, fine X = 5
    EXPECT_EQ(ppu.fineX(), 5);
    EXPECT_EQ(ppu.temporaryAddress() & 0x001F, 15);
    // Second $2005 write: fine Y and coarse Y.
    ppu.writeRegister(5, 0xBD);  // fine Y = 5, coarse Y = 23
    EXPECT_EQ(ppu.temporaryAddress() & 0x7000, 5U << 12);
    EXPECT_EQ(ppu.temporaryAddress() & 0x03E0, 23U << 5);

    // $2006 writes both bytes and copies t into v.
    ppu.writeRegister(6, 0x21);
    ppu.writeRegister(6, 0x5A);
    EXPECT_EQ(ppu.vramAddress(), (0x215A & 0x3FFF));
}

TEST(NesPpuTest, VblankNmiAndPrerenderClear)
{
    PpuFixture fixture(0);
    auto& ppu = *fixture.ppu;
    ASSERT_EQ(ppu.scanline(), 0);
    ASSERT_EQ(ppu.dot(), 0);
    ASSERT_FALSE(ppu.vblankFlag());

    while (!(ppu.scanline() == 241 && ppu.dot() == 1)) {
        ppu.stepDots(1);
    }
    EXPECT_FALSE(ppu.vblankFlag());
    ppu.stepDots(1);  // process line 241 dot 1
    EXPECT_TRUE(ppu.vblankFlag());
    EXPECT_FALSE(ppu.nmiLine());

    ppu.writeRegister(0, 0x80);
    EXPECT_TRUE(ppu.nmiLine());
    ppu.writeRegister(0, 0x00);
    EXPECT_FALSE(ppu.nmiLine());
    ppu.writeRegister(0, 0x80);
    EXPECT_TRUE(ppu.nmiLine());

    // Reading PPUSTATUS reports and clears vblank.
    const uint8_t status = ppu.readRegister(2);
    EXPECT_NE(status & 0x80, 0);
    EXPECT_FALSE(ppu.vblankFlag());
    EXPECT_FALSE(ppu.nmiLine());

    // Restore vblank by reading again next frame? Instead run to pre-render
    // and ensure flags stay cleared there.
    while (!(ppu.scanline() == 261 && ppu.dot() == 1)) {
        ppu.stepDots(1);
    }
    ppu.stepDots(1);
    EXPECT_FALSE(ppu.vblankFlag());
    EXPECT_FALSE(ppu.sprite0HitFlag());
    EXPECT_FALSE(ppu.spriteOverflowFlag());
}

TEST(NesPpuTest, PalHas312LinesAndClearsAtPreRender311)
{
    PpuFixture fixture(0);
    auto& ppu = *fixture.ppu;
    ppu.setRegion(qnemu::FcRegion::pal);
    ppu.reset();

    while (!(ppu.scanline() == 241 && ppu.dot() == 1)) {
        ppu.stepDots(1);
    }
    ppu.stepDots(1);
    EXPECT_TRUE(ppu.vblankFlag());

    while (!(ppu.scanline() == 311 && ppu.dot() == 1)) {
        ppu.stepDots(1);
    }
    EXPECT_TRUE(ppu.vblankFlag());
    ppu.stepDots(1);
    EXPECT_FALSE(ppu.vblankFlag());

    // 311 lines to the pre-render line, then wrap to line 0.
    int dots = 0;
    while (!(ppu.scanline() == 0 && ppu.dot() == 0)) {
        ppu.stepDots(1);
        ++dots;
    }
    EXPECT_EQ(dots, 341 - 2);
}

TEST(NesPpuTest, RendersBackgroundTileAttributeAndRows)
{
    PpuFixture fixture(0, 0x01);  // vertical mirroring
    auto& ppu = *fixture.ppu;

    // Tile 1 in pattern table 0: row 0 has pixel 0 = 1, row 1 has pixel 1 = 1.
    for (int row = 0; row < 8; ++row) {
        fixture.cartridge.chrWrite(static_cast<uint16_t>(0x0010 + row),
            static_cast<uint8_t>(row == 0 ? 0x80 : (row == 1 ? 0x40 : 0x00)));
        fixture.cartridge.chrWrite(static_cast<uint16_t>(0x0018 + row), 0x00);
    }
    // Nametable 0: tile 1 everywhere; attribute table selects palette 1.
    for (int index = 0; index < 960; ++index) {
        fixture.writeVram(static_cast<uint16_t>(0x2000 + index), 1);
    }
    for (int index = 0; index < 64; ++index) {
        fixture.writeVram(static_cast<uint16_t>(0x23C0 + index), 0x01);
    }
    fixture.writePalette(0x00, 0x0F);
    fixture.writePalette(0x04, 0x0F);
    fixture.writePalette(0x05, 0x2A);
    fixture.writePalette(0x06, 0x16);
    fixture.writePalette(0x07, 0x12);

    ppu.writeRegister(0, 0x00);
    fixture.setVramAddress(0x0000);
    ppu.writeRegister(0, 0x00);
    ppu.writeRegister(1, 0x0A);  // background only, left column visible
    fixture.runFrames(2);

    const uint32_t background = qnemu::nesRenderColor(0x2A, qnemu::FcRegion::ntsc, false, 0);
    const uint32_t backdrop = qnemu::nesRenderColor(0x0F, qnemu::FcRegion::ntsc, false, 0);
    EXPECT_EQ(ppu.frameBuffer().at(0, 0), background);
    EXPECT_EQ(ppu.frameBuffer().at(1, 0), backdrop);
    EXPECT_EQ(ppu.frameBuffer().at(0, 1), backdrop);
    EXPECT_EQ(ppu.frameBuffer().at(1, 1), background);
    // Fine Y reaches the next tile row (tile row 1, row 0 -> y = 8).
    EXPECT_EQ(ppu.frameBuffer().at(0, 8), background);
}

TEST(NesPpuTest, RendersSpritesPriorityAndSprite0Hit)
{
    PpuFixture fixture(0, 0x01);
    auto& ppu = *fixture.ppu;

    // Background tile 1 is solid colour 1.
    for (int row = 0; row < 8; ++row) {
        fixture.cartridge.chrWrite(static_cast<uint16_t>(0x0010 + row), 0xFF);
        fixture.cartridge.chrWrite(static_cast<uint16_t>(0x0018 + row), 0x00);
    }
    for (int index = 0; index < 960; ++index) {
        fixture.writeVram(static_cast<uint16_t>(0x2000 + index), 1);
    }
    // Sprite tile 2 at $0020: solid colour 1 as well.
    for (int row = 0; row < 8; ++row) {
        fixture.cartridge.chrWrite(static_cast<uint16_t>(0x0020 + row), 0xFF);
        fixture.cartridge.chrWrite(static_cast<uint16_t>(0x0028 + row), 0x00);
    }
    fixture.writePalette(0x00, 0x0F);
    fixture.writePalette(0x01, 0x01);
    fixture.writePalette(0x11, 0x30);

    // Sprite 0: Y = 0 (appears on scanline 1), tile 2, front, X = 8.
    const std::vector<uint8_t> oam = {0, 2, 0x00, 8, 0xFF, 0, 0, 0};
    for (std::size_t index = 0; index < oam.size(); ++index) {
        ppu.writeRegister(3, static_cast<uint8_t>(index));
        ppu.writeRegister(4, oam[index]);
    }
    ppu.writeRegister(3, 0);

    ppu.writeRegister(0, 0x00);
    fixture.setVramAddress(0x0000);
    ppu.writeRegister(0, 0x00);
    ppu.writeRegister(1, 0x1E);  // background + sprites, no clipping
    fixture.runFrames(2);

    const uint32_t background = qnemu::nesRenderColor(0x01, qnemu::FcRegion::ntsc, false, 0);
    const uint32_t sprite = qnemu::nesRenderColor(0x30, qnemu::FcRegion::ntsc, false, 0);
    EXPECT_EQ(ppu.frameBuffer().at(8, 1), sprite);
    EXPECT_EQ(ppu.frameBuffer().at(7, 1), background);
    EXPECT_EQ(ppu.frameBuffer().at(8, 0), background);
    EXPECT_TRUE(ppu.sprite0HitFlag());
}

TEST(NesPpuTest, Sprite0HitSkipsX255AndLeftClipping)
{
    // Left clipping: sprite 0 at X = 0 overlaps background only at x = 0..7.
    {
        PpuFixture fixture(0, 0x01);
        auto& ppu = *fixture.ppu;
        for (int row = 0; row < 8; ++row) {
            fixture.cartridge.chrWrite(static_cast<uint16_t>(0x0010 + row), 0xFF);
            fixture.cartridge.chrWrite(static_cast<uint16_t>(0x0020 + row), 0xFF);
        }
        for (int index = 0; index < 960; ++index) {
            fixture.writeVram(static_cast<uint16_t>(0x2000 + index), 1);
        }
        fixture.writePalette(0x00, 0x0F);
        fixture.writePalette(0x01, 0x01);
        fixture.writePalette(0x11, 0x30);
        const std::vector<uint8_t> oam = {0, 2, 0x00, 0, 0xFF, 0, 0, 0};
        for (std::size_t index = 0; index < oam.size(); ++index) {
            ppu.writeRegister(3, static_cast<uint8_t>(index));
            ppu.writeRegister(4, oam[index]);
        }
        ppu.writeRegister(3, 0);
        fixture.setVramAddress(0x0000);
        ppu.writeRegister(1, 0x18);  // both layers, left 8 columns clipped
        fixture.runFrames(2);
        EXPECT_FALSE(ppu.sprite0HitFlag());
    }

    // Sprite 0 at X = 255 must not set the hit flag.
    {
        PpuFixture fixture(0, 0x01);
        auto& ppu = *fixture.ppu;
        for (int row = 0; row < 8; ++row) {
            fixture.cartridge.chrWrite(static_cast<uint16_t>(0x0010 + row), 0xFF);
            fixture.cartridge.chrWrite(static_cast<uint16_t>(0x0020 + row), 0xFF);
        }
        for (int index = 0; index < 960; ++index) {
            fixture.writeVram(static_cast<uint16_t>(0x2000 + index), 1);
        }
        fixture.writePalette(0x00, 0x0F);
        fixture.writePalette(0x01, 0x01);
        fixture.writePalette(0x11, 0x30);
        const std::vector<uint8_t> oam = {0, 2, 0x00, 255, 0xFF, 0, 0, 0};
        for (std::size_t index = 0; index < oam.size(); ++index) {
            ppu.writeRegister(3, static_cast<uint8_t>(index));
            ppu.writeRegister(4, oam[index]);
        }
        ppu.writeRegister(3, 0);
        fixture.setVramAddress(0x0000);
        ppu.writeRegister(1, 0x1E);
        fixture.runFrames(2);
        EXPECT_FALSE(ppu.sprite0HitFlag());
    }
}

TEST(NesPpuTest, OddNtscFramesSkipOneDot)
{
    const uint64_t ntscFrame = 262ULL * 341ULL;
    {
        PpuFixture fixture(0);
        auto& ppu = *fixture.ppu;
        ppu.writeRegister(1, 0x0A);
        std::vector<uint64_t> lengths;
        for (int frame = 0; frame < 3; ++frame) {
            uint64_t dots = 0;
            do {
                ppu.stepDots(1);
                ++dots;
            } while (!(ppu.scanline() == 0 && ppu.dot() == 0));
            lengths.push_back(dots);
        }
        EXPECT_EQ(lengths[0], ntscFrame);
        EXPECT_EQ(lengths[1], ntscFrame - 1);
        EXPECT_EQ(lengths[2], ntscFrame);
    }
    {
        PpuFixture fixture(0);
        auto& ppu = *fixture.ppu;
        // Rendering disabled: no odd-frame skip.
        uint64_t dots = 0;
        do {
            ppu.stepDots(1);
            ++dots;
        } while (!(ppu.scanline() == 0 && ppu.dot() == 0));
        EXPECT_EQ(dots, ntscFrame);
    }
    {
        PpuFixture fixture(0);
        auto& ppu = *fixture.ppu;
        ppu.setRegion(qnemu::FcRegion::pal);
        ppu.reset();
        ppu.writeRegister(1, 0x0A);
        const uint64_t palFrame = 312ULL * 341ULL;
        for (int frame = 0; frame < 2; ++frame) {
            uint64_t dots = 0;
            do {
                ppu.stepDots(1);
                ++dots;
            } while (!(ppu.scanline() == 0 && ppu.dot() == 0));
            EXPECT_EQ(dots, palFrame);
        }
    }
}

}  // namespace

}  // namespace qnemuTest
