/*
 *  Copyright [2022] <qazxdrcssc2006@163.com>
 */

#include <cstdint>
#include <memory>
#include <utility>

#include <gtest/gtest.h>

#include "qnemu/gb/gpu/CgbPpu.h"
#include "qnemu/gb/gpu/DmgPpu.h"
#include "qnemu/gb/gpu/GbPpu.h"
#include "qnemu/gb/interrupt/GbInterruptHandler.h"
#include "qnemu/gb/sgb/GbSgb.h"
#include "qnemu/gb/sgb/SgbVideo.h"
#include "tests/support/MemoryDisplay.h"

namespace qnemuTest
{

class GbPpuTest : public testing::Test
{
protected:
    void SetUp() override
    {
        ppu = std::make_unique<qnemu::DmgPpu>(display, interruptHandler);
    }

    std::shared_ptr<MemoryDisplay> display = std::make_shared<MemoryDisplay>();
    std::shared_ptr<qnemu::GbInterruptHandler> interruptHandler = std::make_shared<qnemu::GbInterruptHandler>();
    std::unique_ptr<qnemu::GbPpu> ppu;
};

TEST_F(GbPpuTest, ResetState)
{
    EXPECT_EQ(ppu->read(0xFF40), 0x91);
    EXPECT_EQ(ppu->read(0xFF44), 0x00);
    EXPECT_EQ(ppu->currentMode(), 2);
    EXPECT_TRUE(ppu->isLcdEnable());
    EXPECT_EQ(ppu->frameCount(), 0U);
}

TEST_F(GbPpuTest, ModeTransitionsFollowTheDotClock)
{
    for (int i = 0; i < 80; ++i) {
        ppu->step();
    }
    EXPECT_EQ(ppu->currentMode(), 2);

    ppu->step();
    EXPECT_EQ(ppu->currentMode(), 3);

    while (ppu->currentMode() != 0) {
        ppu->step();
    }
    EXPECT_EQ(ppu->read(0xFF44), 0x00);

    for (int i = 0; i < 204; ++i) {
        ppu->step();
    }
    EXPECT_EQ(ppu->read(0xFF44), 0x01);
}

TEST_F(GbPpuTest, VBlankPresentsOneFrame)
{
    for (int i = 0; i < 70224 * 2 && ppu->frameCount() == 0; ++i) {
        ppu->step();
    }

    EXPECT_EQ(ppu->frameCount(), 1U);
    EXPECT_EQ(display->frameCount, 1U);
    EXPECT_EQ(ppu->read(0xFF44), 144);
    EXPECT_EQ(ppu->currentMode(), 1);
}

TEST_F(GbPpuTest, SgbPresentsBorderFrame)
{
    qnemu::GbSgb sgb;
    sgb.reset();
    qnemu::SgbColorizer colorizer(sgb);
    qnemu::SgbFrameSink frameSink(sgb, *display);
    ppu->setColorizer(&colorizer);
    ppu->setFrameSink(&frameSink);

    for (int i = 0; i < 70224 * 2 && ppu->frameCount() == 0; ++i) {
        ppu->step();
    }

    EXPECT_EQ(ppu->frameCount(), 1U);
    EXPECT_EQ(display->frameCount, 0U);
    EXPECT_EQ(display->sgbFrameCount, 1U);
    EXPECT_EQ(display->lastSgbFrame.at(48, 40), ppu->frameBuffer().at(0, 0));
}

TEST_F(GbPpuTest, OamDmaCopiesOneBytePerFourCycles)
{
    ppu->write(0xFF40, 0x00);
    ppu->setExternalRead([](uint16_t address) {
        return static_cast<uint8_t>(address & 0xFF);
    });
    ppu->write(0xFF46, 0x02);

    for (int i = 0; i < 648; ++i) {
        ppu->step();
    }

    EXPECT_EQ(ppu->read(0xFF46), 0x02);
    EXPECT_EQ(ppu->read(0xFE00), 0x00);
    EXPECT_EQ(ppu->read(0xFE01), 0x01);
    EXPECT_EQ(ppu->read(0xFE9F), 0x9F);
}

TEST_F(GbPpuTest, DmgDoesNotExposeCgbVideoRegisters)
{
    EXPECT_EQ(ppu->read(0xFF4F), 0xFF);
    EXPECT_EQ(ppu->read(0xFF55), 0xFF);
    EXPECT_EQ(ppu->read(0xFF68), 0xFF);
    EXPECT_EQ(ppu->read(0xFF6C), 0xFF);

    ppu->write(0xFF4F, 0x01);
    ppu->write(0xFF68, 0x80);
    ppu->write(0xFF6C, 0x01);
    EXPECT_EQ(ppu->read(0xFF4F), 0xFF);
    EXPECT_EQ(ppu->read(0xFF68), 0xFF);
    EXPECT_EQ(ppu->read(0xFF6C), 0xFF);
}

TEST_F(GbPpuTest, HdmaCopiesAWholeBlock)
{
    qnemu::CgbPpu cgbPpu(display, interruptHandler);
    cgbPpu.write(0xFF40, 0x00);
    cgbPpu.setExternalRead([](uint16_t address) {
        return static_cast<uint8_t>(address & 0xFF);
    });
    cgbPpu.write(0xFF51, 0x02);
    cgbPpu.write(0xFF52, 0x00);
    cgbPpu.write(0xFF53, 0x00);
    cgbPpu.write(0xFF54, 0x00);
    cgbPpu.write(0xFF55, 0x00);

    for (int i = 0; i < 32; ++i) {
        cgbPpu.step();
    }

    for (int i = 0; i < 16; ++i) {
        EXPECT_EQ(cgbPpu.read(static_cast<uint16_t>(0x8000 + i)), i);
    }
    EXPECT_EQ(cgbPpu.read(0xFF55), 0xFF);
}

TEST_F(GbPpuTest, HdmaStartedWhileLcdOffCompletesImmediately)
{
    qnemu::CgbPpu cgbPpu(display, interruptHandler);
    cgbPpu.write(0xFF40, 0x00);
    cgbPpu.setExternalRead([](uint16_t address) {
        return static_cast<uint8_t>(address & 0xFF);
    });
    cgbPpu.write(0xFF51, 0x02);
    cgbPpu.write(0xFF52, 0x00);
    cgbPpu.write(0xFF53, 0x00);
    cgbPpu.write(0xFF54, 0x00);
    cgbPpu.write(0xFF55, 0x81);

    EXPECT_EQ(cgbPpu.read(0xFF55), 0xFF);
    for (int i = 0; i < 32; ++i) {
        EXPECT_EQ(cgbPpu.read(static_cast<uint16_t>(0x8000 + i)), i);
    }
}

TEST_F(GbPpuTest, HdmaStartedDuringHblankCopiesFirstBlockToTheSelectedBank)
{
    qnemu::CgbPpu cgbPpu(display, interruptHandler);
    cgbPpu.setExternalRead([](uint16_t address) {
        return static_cast<uint8_t>(0xA0 | (address & 0x0F));
    });
    for (int i = 0; i < 400 && cgbPpu.currentMode() != 0; ++i) {
        cgbPpu.step();
    }
    ASSERT_EQ(cgbPpu.currentMode(), 0);

    const uint8_t bank0Value = cgbPpu.read(0x8000);
    cgbPpu.write(0xFF4F, 0x01);
    cgbPpu.write(0xFF51, 0x02);
    cgbPpu.write(0xFF52, 0x00);
    cgbPpu.write(0xFF53, 0x00);
    cgbPpu.write(0xFF54, 0x00);
    cgbPpu.write(0xFF55, 0x80);
    cgbPpu.write(0xFF4F, 0x00);

    EXPECT_EQ(cgbPpu.read(0xFF55), 0xFF);
    EXPECT_EQ(cgbPpu.read(0x8000), bank0Value);

    cgbPpu.write(0xFF4F, 0x01);
    for (int i = 0; i < 16; ++i) {
        EXPECT_EQ(cgbPpu.read(static_cast<uint16_t>(0x8000 + i)),
            static_cast<uint8_t>(0xA0 | i));
    }
}

TEST_F(GbPpuTest, HdmaSourceKeepsTheFullHighByte)
{
    qnemu::CgbPpu cgbPpu(display, interruptHandler);
    cgbPpu.write(0xFF40, 0x00);
    uint16_t source = 0;
    cgbPpu.setExternalRead([&source](uint16_t address) {
        source = address;
        return 0x5A;
    });
    cgbPpu.write(0xFF51, 0xD0);
    cgbPpu.write(0xFF52, 0x00);
    cgbPpu.write(0xFF53, 0x00);
    cgbPpu.write(0xFF54, 0x00);
    cgbPpu.write(0xFF55, 0x00);

    for (int i = 0; i < 32; ++i) {
        cgbPpu.step();
    }

    EXPECT_EQ(source, 0xD00F);
    EXPECT_EQ(cgbPpu.read(0x8000), 0x5A);
}

TEST_F(GbPpuTest, CgbCompatibilityModeLocksPaletteDataAndObjectPriority)
{
    qnemu::CgbPpu cgbPpu(display, interruptHandler);
    cgbPpu.write(0xFF40, 0x00);

    for (const auto [spec, data] : {
             std::pair<uint16_t, uint16_t> {0xFF68, 0xFF69},
             std::pair<uint16_t, uint16_t> {0xFF6A, 0xFF6B}}) {
        cgbPpu.write(spec, 0x00);
        cgbPpu.write(data, 0x5A);
        EXPECT_EQ(cgbPpu.read(data), 0x5A);
    }

    cgbPpu.write(0xFF6C, 0x01);
    EXPECT_EQ(cgbPpu.read(0xFF6C), 0xFF);

    cgbPpu.setDmgMode(true);
    EXPECT_EQ(cgbPpu.read(0xFF69), 0xFF);
    EXPECT_EQ(cgbPpu.read(0xFF6B), 0xFF);
    EXPECT_EQ(cgbPpu.read(0xFF6C), 0xFF);

    cgbPpu.write(0xFF69, 0xA5);
    cgbPpu.write(0xFF6B, 0xA5);
    cgbPpu.write(0xFF6C, 0x00);
    cgbPpu.write(0xFF55, 0x00);
    cgbPpu.setDmgMode(false);

    EXPECT_EQ(cgbPpu.read(0xFF69), 0x5A);
    EXPECT_EQ(cgbPpu.read(0xFF6B), 0x5A);
    EXPECT_EQ(cgbPpu.read(0xFF6C), 0xFF);
    EXPECT_EQ(cgbPpu.read(0xFF55), 0xFF);
}

TEST_F(GbPpuTest, CgbMode2StatInterruptPrecedesVBlankByOneDot)
{
    qnemu::CgbPpu cgbPpu(display, interruptHandler);
    cgbPpu.write(0xFF41, 0x20);

    while (cgbPpu.read(0xFF44) != 143) {
        cgbPpu.step();
    }
    for (int i = 0; i < 455; ++i) {
        cgbPpu.step();
    }

    interruptHandler->write(0xFF0F, 0x00);
    cgbPpu.step();
    EXPECT_NE(interruptHandler->read(0xFF0F) & 0x02, 0);
    EXPECT_EQ(cgbPpu.frameCount(), 0U);

    cgbPpu.step();
    EXPECT_EQ(cgbPpu.frameCount(), 1U);
}

TEST_F(GbPpuTest, DmgMode2StatInterruptStartsWithVBlank)
{
    ppu->write(0xFF41, 0x20);

    while (ppu->read(0xFF44) != 143) {
        ppu->step();
    }
    for (int i = 0; i < 455; ++i) {
        ppu->step();
    }

    interruptHandler->write(0xFF0F, 0x00);
    ppu->step();
    EXPECT_EQ(interruptHandler->read(0xFF0F) & 0x02, 0);
    EXPECT_EQ(ppu->frameCount(), 0U);

    ppu->step();
    EXPECT_NE(interruptHandler->read(0xFF0F) & 0x02, 0);
    EXPECT_EQ(ppu->frameCount(), 1U);
}

TEST_F(GbPpuTest, DmgLyc144InterruptLatchesWithVBlank)
{
    ppu->write(0xFF45, 144);
    ppu->write(0xFF41, 0x40);

    while (ppu->read(0xFF44) != 143) {
        ppu->step();
    }
    for (int i = 0; i < 455; ++i) {
        ppu->step();
    }

    interruptHandler->write(0xFF0F, 0x00);
    ppu->step();
    EXPECT_EQ(ppu->read(0xFF44), 144);
    EXPECT_EQ(ppu->currentMode(), 0);
    EXPECT_EQ(interruptHandler->read(0xFF0F) & 0x02, 0);
    EXPECT_EQ(ppu->frameCount(), 0U);

    ppu->step();
    EXPECT_EQ(ppu->currentMode(), 1);
    EXPECT_EQ(ppu->frameCount(), 1U);
    EXPECT_EQ(interruptHandler->read(0xFF0F) & 0x03, 0x03);
}

TEST_F(GbPpuTest, DmgLycLineHandsOffToMode2WithoutStatRetrigger)
{
    ppu->write(0xFF45, 0x01);
    ppu->write(0xFF41, 0x60);

    while (ppu->read(0xFF44) != 1) {
        ppu->step();
    }
    interruptHandler->write(0xFF0F, 0x00);

    // Line 1 matches LYC, so entering mode 2 raises the STAT line.
    ppu->step();
    EXPECT_NE(interruptHandler->read(0xFF0F) & 0x02, 0);
    interruptHandler->write(0xFF0F, 0x00);

    // LYC stops matching on line 2, but mode 2 starts at the same line
    // boundary.  The STAT line must stay asserted rather than pulse low and
    // high again, which would request a second STAT interrupt.
    while (ppu->read(0xFF44) != 2) {
        ppu->step();
    }
    ppu->step();
    EXPECT_EQ(interruptHandler->read(0xFF0F) & 0x02, 0);

    // A following non-matching line must still raise mode-2 normally.
    while (ppu->read(0xFF44) != 3) {
        ppu->step();
    }
    interruptHandler->write(0xFF0F, 0x00);
    ppu->step();
    EXPECT_NE(interruptHandler->read(0xFF0F) & 0x02, 0);
}

TEST_F(GbPpuTest, LycCoincidenceClearsAtVisibleLineBoundary)
{
    // LYC=0 matches line 0.
    while (ppu->read(0xFF44) != 1) {
        ppu->step();
    }

    // The LY increment clears the visible LY=LYC flag immediately, before the
    // next line enters mode 2.
    EXPECT_EQ(ppu->read(0xFF41) & 0x07, 0x00);

    ppu->step();
    EXPECT_EQ(ppu->read(0xFF41) & 0x07, 0x02);
}

TEST_F(GbPpuTest, DmgStatWriteRaisesSpuriousInterruptInVBlank)
{
    ppu->write(0xFF41, 0x00);
    while (ppu->currentMode() != 1) {
        ppu->step();
    }
    interruptHandler->write(0xFF0F, 0x00);

    // Writing STAT on DMG briefly enables every STAT source, including
    // mode 1, which is active during VBlank.
    ppu->write(0xFF41, 0x40);
    EXPECT_NE(interruptHandler->read(0xFF0F) & 0x02, 0);
}

TEST_F(GbPpuTest, DmgStatWriteWhileLcdOffDoesNotRaiseInterrupt)
{
    ppu->write(0xFF40, 0x00);
    interruptHandler->write(0xFF0F, 0x00);

    ppu->write(0xFF41, 0x40);
    EXPECT_EQ(interruptHandler->read(0xFF0F) & 0x02, 0);
}

TEST_F(GbPpuTest, StatInterruptStaysInactiveWhileLcdOff)
{
    ppu->write(0xFF41, 0x08);
    ppu->write(0xFF40, 0x00);
    interruptHandler->write(0xFF0F, 0x00);

    for (int i = 0; i < 1000; ++i) {
        ppu->step();
    }
    EXPECT_EQ(interruptHandler->read(0xFF0F) & 0x02, 0);
}

TEST_F(GbPpuTest, RetainedLycCoincidenceDoesNotRaiseInterruptWhenLcdReenabled)
{
    ppu->write(0xFF45, 144);
    ppu->write(0xFF41, 0x40);
    while (ppu->currentMode() != 1) {
        ppu->step();
    }
    interruptHandler->write(0xFF0F, 0x00);

    ppu->write(0xFF40, 0x00);
    EXPECT_EQ(ppu->read(0xFF41) & 0x04, 0x04);

    // LYC writes do nothing while the comparison clock is stopped.
    ppu->write(0xFF45, 0x00);
    EXPECT_EQ(ppu->read(0xFF41) & 0x04, 0x04);

    // Re-enabling compares LY=0 with LYC=0, which is the same result, so no
    // new STAT interrupt edge is created.
    ppu->write(0xFF40, 0x80);
    EXPECT_EQ(ppu->read(0xFF41) & 0x04, 0x04);
    EXPECT_EQ(interruptHandler->read(0xFF0F) & 0x02, 0);
}

TEST_F(GbPpuTest, NewLycCoincidenceOnLcdReenableRaisesInterrupt)
{
    ppu->write(0xFF45, 0x00);
    ppu->write(0xFF41, 0x40);
    while (ppu->currentMode() != 1) {
        ppu->step();
    }
    ppu->write(0xFF40, 0x00);
    interruptHandler->write(0xFF0F, 0x00);
    EXPECT_EQ(ppu->read(0xFF41) & 0x04, 0);

    // The stopped comparator retained "not equal"; enabling it now matches
    // LY=0 with LYC=0 and must raise a STAT interrupt.
    ppu->write(0xFF40, 0x80);
    EXPECT_EQ(ppu->read(0xFF41) & 0x04, 0x04);
    EXPECT_NE(interruptHandler->read(0xFF0F) & 0x02, 0);
}

TEST_F(GbPpuTest, DmgStatRewriteWithSameEnableValueRaisesSpuriousInterrupt)
{
    ppu->write(0xFF41, 0x08);
    while (ppu->currentMode() != 2) {
        ppu->step();
    }
    interruptHandler->write(0xFF0F, 0x00);

    // The DMG STAT write quirk applies to every write, even when the
    // written enable bits match the previous value.
    ppu->write(0xFF41, 0x08);
    EXPECT_NE(interruptHandler->read(0xFF0F) & 0x02, 0);
}

TEST_F(GbPpuTest, DmgStatRewriteInVBlankRaisesSpuriousInterrupt)
{
    ppu->write(0xFF41, 0x40);
    while (ppu->currentMode() != 1) {
        ppu->step();
    }
    interruptHandler->write(0xFF0F, 0x00);

    // Road Rash rewrites STAT=$40 during VBlank while already enabled for
    // LYC; the transient all-sources write must still pulse mode 1.
    ppu->write(0xFF41, 0x40);
    EXPECT_NE(interruptHandler->read(0xFF0F) & 0x02, 0);
}

TEST_F(GbPpuTest, CgbStatWriteDoesNotRaiseSpuriousInterrupt)
{
    qnemu::CgbPpu cgbPpu(display, interruptHandler);
    cgbPpu.write(0xFF41, 0x00);
    while (cgbPpu.currentMode() != 1) {
        cgbPpu.step();
    }
    interruptHandler->write(0xFF0F, 0x00);

    cgbPpu.write(0xFF41, 0x40);
    EXPECT_EQ(interruptHandler->read(0xFF0F) & 0x02, 0);
}

TEST_F(GbPpuTest, LycInterruptIsRequestedOnCoincidence)
{
    interruptHandler->write(0xFFFF, 0x02);
    ppu->write(0xFF45, 0x01);
    ppu->write(0xFF41, 0x40);

    for (int i = 0; i < 456 * 2; ++i) {
        ppu->step();
    }

    EXPECT_NE(interruptHandler->read(0xFF0F) & 0x02, 0);
}

TEST_F(GbPpuTest, DisablingLcdResetsLyAndMode)
{
    ppu->write(0xFF40, 0x00);
    ppu->step();

    EXPECT_EQ(ppu->read(0xFF44), 0x00);
    EXPECT_EQ(ppu->currentMode(), 0);
    EXPECT_FALSE(ppu->isLcdEnable());
}

TEST_F(GbPpuTest, LcdEnableStartsLineZeroInModeZero)
{
    ppu->write(0xFF40, 0x00);
    ppu->step();
    ppu->write(0xFF40, 0x91);

    for (int i = 0; i < 79; ++i) {
        ppu->step();
    }
    EXPECT_EQ(ppu->read(0xFF44), 0x00);
    EXPECT_EQ(ppu->currentMode(), 0);

    ppu->step();
    EXPECT_EQ(ppu->currentMode(), 3);

    for (int i = 0; i < 371; ++i) {
        ppu->step();
    }
    EXPECT_EQ(ppu->read(0xFF44), 0x00);
    ppu->step();
    EXPECT_EQ(ppu->read(0xFF44), 0x01);
}

TEST_F(GbPpuTest, PixelFifoEmitsBackgroundDuringModeThree)
{
    ppu->write(0xFF40, 0x00);
    ppu->write(0x8000, 0xFF);
    ppu->write(0x8001, 0xFF);
    ppu->write(0x9800, 0x00);
    ppu->write(0xFF40, 0x91);

    for (int i = 0; i < 100; ++i) {
        ppu->step();
    }

    EXPECT_EQ(ppu->currentMode(), 3);
    EXPECT_EQ(ppu->frameBuffer().at(0, 0), qnemu::rgb(0, 0, 0));
    EXPECT_EQ(ppu->frameBuffer().at(10, 0), qnemu::rgb(255, 255, 255));
}

}  // namespace qnemuTest
