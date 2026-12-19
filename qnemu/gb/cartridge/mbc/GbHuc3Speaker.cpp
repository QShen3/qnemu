/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

#include "qnemu/gb/cartridge/mbc/GbHuc3Speaker.h"
#include "qnemu/gb/const.h"

namespace qnemu
{

namespace
{

constexpr uint32_t msToCycles(const uint32_t ms)
{
    return static_cast<uint32_t>((static_cast<uint64_t>(ms) * CpuFrequency) / 1000U);
}

constexpr double fadeCycles = 256.0;

// Tone 0: old cellphone ringing -- two warbling ring bursts.
constexpr std::array<GbHuc3Speaker::ToneSegment, 21> tone0 = {{
    {msToCycles(40), 1600.0, 0.85, 0.85},
    {msToCycles(40), 1150.0, 0.85, 0.85},
    {msToCycles(40), 1600.0, 0.85, 0.85},
    {msToCycles(40), 1150.0, 0.85, 0.85},
    {msToCycles(40), 1600.0, 0.85, 0.85},
    {msToCycles(40), 1150.0, 0.85, 0.85},
    {msToCycles(40), 1600.0, 0.85, 0.85},
    {msToCycles(40), 1150.0, 0.85, 0.85},
    {msToCycles(40), 1600.0, 0.85, 0.85},
    {msToCycles(40), 1150.0, 0.85, 0.85},
    {msToCycles(180), 0.0, 0.0, 0.0},
    {msToCycles(40), 1600.0, 0.85, 0.85},
    {msToCycles(40), 1150.0, 0.85, 0.85},
    {msToCycles(40), 1600.0, 0.85, 0.85},
    {msToCycles(40), 1150.0, 0.85, 0.85},
    {msToCycles(40), 1600.0, 0.85, 0.85},
    {msToCycles(40), 1150.0, 0.85, 0.85},
    {msToCycles(40), 1600.0, 0.85, 0.85},
    {msToCycles(40), 1150.0, 0.85, 0.85},
    {msToCycles(40), 1600.0, 0.85, 0.85},
    {msToCycles(40), 1150.0, 0.85, 0.85},
}};

// Tone 1: deep beeping.
constexpr std::array<GbHuc3Speaker::ToneSegment, 7> tone1 = {{
    {msToCycles(130), 330.0, 0.85, 0.85},
    {msToCycles(90), 0.0, 0.0, 0.0},
    {msToCycles(130), 330.0, 0.85, 0.85},
    {msToCycles(90), 0.0, 0.0, 0.0},
    {msToCycles(130), 330.0, 0.85, 0.85},
    {msToCycles(90), 0.0, 0.0, 0.0},
    {msToCycles(130), 330.0, 0.85, 0.85},
}};

// Tone 2: fast, long, annoying beeping.
constexpr std::array<GbHuc3Speaker::ToneSegment, 43> tone2 = {{
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
    {msToCycles(45), 0.0, 0.0, 0.0},
    {msToCycles(55), 2093.0, 0.8, 0.8},
}};

// Tone 3: two-note "bing bong" chime with a gentle decay.
constexpr std::array<GbHuc3Speaker::ToneSegment, 3> tone3 = {{
    {msToCycles(360), 1318.5, 0.9, 0.35},
    {msToCycles(15), 0.0, 0.0, 0.0},
    {msToCycles(520), 987.8, 0.9, 0.25},
}};

}  // namespace

void GbHuc3Speaker::startTone(const uint8_t selection)
{
    stop();
    tone_ = static_cast<uint8_t>(selection & 0x03);
    program_ = programFor(tone_);
    active_ = true;
    segmentIndex_ = 0;
    beginSegment();
}

void GbHuc3Speaker::stop()
{
    active_ = false;
    level_ = 0;
    program_ = {nullptr, 0};
    segmentIndex_ = 0;
    segmentCycles_ = 0;
    cyclesElapsed_ = 0;
    cyclesRemaining_ = 0;
    phaseAccumulator_ = 0;
    phaseStep_ = 0;
    segmentStartAmplitude_ = 0;
    segmentEndAmplitude_ = 0;
}

void GbHuc3Speaker::reset()
{
    stop();
    tone_ = 0;
}

void GbHuc3Speaker::step()
{
    if (!active_ || program_.segments == nullptr || segmentIndex_ >= program_.count) {
        return;
    }

    const ToneSegment& segment = program_.segments[segmentIndex_];
    double amplitude = 0;
    if (segment.frequency > 0.0) {
        const double progress = segmentCycles_ > 0
            ? static_cast<double>(cyclesElapsed_) / static_cast<double>(segmentCycles_)
            : 1.0;
        const double base = segmentStartAmplitude_
            + (segmentEndAmplitude_ - segmentStartAmplitude_) * progress;
        double edge = 1.0;
        if (static_cast<double>(cyclesElapsed_) < fadeCycles) {
            edge = static_cast<double>(cyclesElapsed_) / fadeCycles;
        }
        if (static_cast<double>(cyclesRemaining_) < fadeCycles) {
            edge = std::min(edge, static_cast<double>(cyclesRemaining_) / fadeCycles);
        }
        amplitude = base * edge;
    }

    const double sign = (phaseAccumulator_ & 0x80000000U) != 0 ? 1.0 : -1.0;
    level_ = amplitude * sign;
    phaseAccumulator_ += phaseStep_;

    ++cyclesElapsed_;
    --cyclesRemaining_;
    if (cyclesRemaining_ == 0) {
        ++segmentIndex_;
        beginSegment();
    }
}

GbHuc3Speaker::ToneProgram GbHuc3Speaker::programFor(const uint8_t selection)
{
    switch (selection & 0x03) {
    case 0:
        return {tone0.data(), tone0.size()};
    case 1:
        return {tone1.data(), tone1.size()};
    case 2:
        return {tone2.data(), tone2.size()};
    default:
        return {tone3.data(), tone3.size()};
    }
}

void GbHuc3Speaker::beginSegment()
{
    while (program_.segments != nullptr && segmentIndex_ < program_.count) {
        const ToneSegment& segment = program_.segments[segmentIndex_];
        if (segment.cycles == 0) {
            ++segmentIndex_;
            continue;
        }
        segmentCycles_ = segment.cycles;
        cyclesElapsed_ = 0;
        cyclesRemaining_ = segment.cycles;
        segmentStartAmplitude_ = segment.startAmplitude;
        segmentEndAmplitude_ = segment.endAmplitude;
        phaseAccumulator_ = 0;
        phaseStep_ = segment.frequency > 0.0
            ? static_cast<uint32_t>(segment.frequency * 4294967296.0
                / static_cast<double>(CpuFrequency) + 0.5)
            : 0;
        return;
    }

    active_ = false;
    level_ = 0;
}

}  // namespace qnemu
