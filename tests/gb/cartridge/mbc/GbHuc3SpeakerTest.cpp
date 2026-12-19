/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <array>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "qnemu/gb/cartridge/mbc/GbHuc3Speaker.h"
#include "qnemu/gb/cartridge/mbc/GbMbcFactory.h"
#include "qnemu/gb/const.h"

namespace qnemuTest
{

TEST(GbHuc3SpeakerTest, BuiltInTonesPlayAndFinish)
{
    for (uint8_t tone = 0; tone < qnemu::GbHuc3Speaker::toneCount; ++tone) {
        qnemu::GbHuc3Speaker speaker;
        speaker.startTone(tone);
        EXPECT_TRUE(speaker.isPlaying());
        EXPECT_EQ(speaker.currentTone(), tone);

        bool sawPositive = false;
        bool sawNegative = false;
        uint32_t cycles = 0;
        const uint32_t maxCycles = 3U * qnemu::CpuFrequency;
        while (speaker.isPlaying() && cycles < maxCycles) {
            speaker.step();
            const double level = speaker.sampleLevel();
            if (level > 0.05) {
                sawPositive = true;
            }
            if (level < -0.05) {
                sawNegative = true;
            }
            ++cycles;
        }

        EXPECT_FALSE(speaker.isPlaying());
        EXPECT_LT(cycles, maxCycles);
        EXPECT_GT(cycles, qnemu::CpuFrequency / 2);
        EXPECT_TRUE(sawPositive);
        EXPECT_TRUE(sawNegative);
    }
}

TEST(GbHuc3SpeakerTest, StopAndResetSilenceOutput)
{
    qnemu::GbHuc3Speaker speaker;
    speaker.startTone(2);
    for (int i = 0; i < 100000 && speaker.sampleLevel() == 0.0; ++i) {
        speaker.step();
    }
    EXPECT_TRUE(speaker.isPlaying());
    EXPECT_NE(speaker.sampleLevel(), 0.0);

    speaker.stop();
    EXPECT_FALSE(speaker.isPlaying());
    EXPECT_EQ(speaker.sampleLevel(), 0.0);

    speaker.reset();
    EXPECT_FALSE(speaker.isPlaying());
    EXPECT_EQ(speaker.sampleLevel(), 0.0);
    EXPECT_EQ(speaker.currentTone(), 0);
}

TEST(GbHuc3SpeakerTest, FactorySharesSpeakerForHostMixing)
{
    auto speaker = std::make_shared<qnemu::GbHuc3Speaker>();
    const qnemu::GbMbcFactory factory(nullptr, speaker);
    std::vector<std::array<uint8_t, qnemu::RomBankSize>> romBanks(4);
    std::vector<std::array<uint8_t, qnemu::RamBankSize>> ramBanks(1);
    auto mbc = factory.create(std::move(romBanks), std::move(ramBanks), 0xFE);

    const auto command = [&mbc](uint8_t value) {
        mbc->write(0x0000, 0x0B);
        mbc->write(0xA000, value);
        mbc->write(0x0000, 0x0D);
        mbc->write(0xA000, 0xFE);
    };
    const auto writeRegister = [&command](uint8_t index, uint8_t value) {
        command(static_cast<uint8_t>(0x40 | (index & 0x0F)));
        command(static_cast<uint8_t>(0x50 | ((index >> 4) & 0x0F)));
        command(static_cast<uint8_t>(0x20 | (value & 0x0F)));
    };

    writeRegister(0x26, 3);
    writeRegister(0x27, 1);
    command(0x6E);
    command(0x6E);

    EXPECT_TRUE(speaker->isPlaying());
    EXPECT_EQ(speaker->currentTone(), 3);
}

}  // namespace qnemuTest
