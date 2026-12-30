/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "qnemu/fc/Fc.h"
#include "qnemu/fc/FcPlatform.h"
#include "qnemu/fc/cartridge/NesCartridge.h"
#include "qnemu/fc/ppu/NesPalette.h"
#include "qnemu/sound/SoundInterface.h"
#include "tests/fc/FcTestUtils.h"

namespace qnemuTest
{

namespace
{

class FakeSound final : public qnemu::SoundInterface
{
public:
    void enable() override { ++enables; }
    void disable() override { ++disables; }
    void flush() override { ++flushes; }
    void addSamples(const int16_t*, std::size_t) override { ++batches; }

    int enables = 0;
    int disables = 0;
    int flushes = 0;
    int batches = 0;
};

/// Builds an NROM image whose reset code writes palette/CHR/nametable data and
/// enables background rendering, then loops forever.
std::vector<uint8_t> makeRenderProgram()
{
    std::vector<uint8_t> image = makeNromImage(1, 0, 0x01);
    std::vector<uint8_t> program;
    auto emit = [&program](std::initializer_list<uint8_t> bytes) {
        program.insert(program.end(), bytes.begin(), bytes.end());
    };

    emit({0x78, 0xD8, 0xA2, 0xFF, 0x9A});  // SEI CLD LDX #$FF TXS
    emit({0xA9, 0x00, 0x8D, 0x00, 0x20, 0x8D, 0x01, 0x20});  // ctrl/mask = 0

    // Palette at $3F00: backdrop 0F, then 01 02 03.
    emit({0xA9, 0x3F, 0x8D, 0x06, 0x20, 0xA9, 0x00, 0x8D, 0x06, 0x20});
    for (uint8_t color : {uint8_t(0x0F), uint8_t(0x01), uint8_t(0x02), uint8_t(0x03)}) {
        emit({0xA9, color, 0x8D, 0x07, 0x20});
    }

    // CHR RAM tile 1 at $0010: low plane = 0x80 on every row, high plane = 0.
    emit({0xA9, 0x00, 0x8D, 0x06, 0x20, 0xA9, 0x10, 0x8D, 0x06, 0x20});
    emit({0xA9, 0x80});
    for (int index = 0; index < 8; ++index) {
        emit({0x8D, 0x07, 0x20});
    }
    emit({0xA9, 0x00});
    for (int index = 0; index < 8; ++index) {
        emit({0x8D, 0x07, 0x20});
    }

    // Nametable $2000 position 0 = tile 1.
    emit({0xA9, 0x20, 0x8D, 0x06, 0x20, 0xA9, 0x00, 0x8D, 0x06, 0x20,
        0xA9, 0x01, 0x8D, 0x07, 0x20});

    // Scroll to (0, 0), enable background rendering with left column shown.
    emit({0xA9, 0x00, 0x8D, 0x00, 0x20, 0x8D, 0x05, 0x20, 0x8D, 0x05, 0x20,
        0xA9, 0x0A, 0x8D, 0x01, 0x20});

    const uint16_t loopAddress = static_cast<uint16_t>(0xC000U + program.size());
    emit({0x4C, static_cast<uint8_t>(loopAddress & 0xFF),
        static_cast<uint8_t>(loopAddress >> 8)});

    for (std::size_t index = 0; index < program.size(); ++index) {
        image[16 + index] = program[index];
    }
    // Reset vector at $FFFC -> $C000.
    image[16 + 0x3FFC] = 0x00;
    image[16 + 0x3FFD] = 0xC0;
    return image;
}

}  // namespace

TEST(FcTest, PlatformRunsNromProgramAndPresents256x240Frames)
{
    for (qnemu::FcRegion region : {qnemu::FcRegion::ntsc, qnemu::FcRegion::pal}) {
        auto cartridge = std::make_shared<qnemu::NesCartridge>();
        cartridge->load(makeRenderProgram());
        auto display = std::make_shared<FakeDisplay>();
        qnemu::FcPlatform platform(region, cartridge, display, nullptr, nullptr);
        platform.reset();
        EXPECT_EQ(platform.frameSize(), (std::pair<int, int> {256, 240}));
        EXPECT_NEAR(platform.frameRate(), qnemu::fcFrameRate(region), 0.0001);
        EXPECT_FALSE(platform.isCpuStopped());

        uint64_t steps = 0;
        while (platform.frameCount() < 3 && steps < 500000) {
            platform.step();
            ++steps;
        }
        ASSERT_GE(platform.frameCount(), 3U);
        EXPECT_GE(display->presentedFrames, 3);
        EXPECT_EQ(display->lastWidth, 256);
        EXPECT_EQ(display->lastHeight, 240);
        ASSERT_EQ(display->pixels.size(), 256U * 240U);
        const uint32_t expectedPixel0 = qnemu::nesRenderColor(0x01, region, false, 0);
        const uint32_t expectedBackdrop = qnemu::nesRenderColor(0x0F, region, false, 0);
        EXPECT_EQ(display->pixels[0], expectedPixel0);
        EXPECT_EQ(display->pixels[1], expectedBackdrop);
        EXPECT_EQ(display->pixels[256], expectedPixel0);  // next scanline
    }
}

TEST(FcTest, FacadeReportsFrameSizeAndForwardsSoundState)
{
    auto display = std::make_shared<FakeDisplay>();
    auto input = std::make_shared<FakeInput>();
    auto sound = std::make_unique<FakeSound>();
    FakeSound* soundPtr = sound.get();

    qnemu::Fc fc(qnemu::FcRegion::ntsc, display, std::move(sound), input);
    EXPECT_EQ(fc.frameSize(), (std::pair<int, int> {256, 240}));
    EXPECT_EQ(fc.region(), qnemu::FcRegion::ntsc);
    EXPECT_FALSE(fc.isPaused());

    fc.setSoundEnabled(false);
    EXPECT_EQ(soundPtr->disables, 1);
    fc.setSoundEnabled(true);
    EXPECT_EQ(soundPtr->enables, 1);

    fc.loadCartridge(makeRenderProgram(), "fc-facade-test");
    fc.setPaused(true);
    EXPECT_TRUE(fc.isPaused());
    fc.stop();
    EXPECT_GE(display->presentedFrames, 0);
}

}  // namespace qnemuTest
