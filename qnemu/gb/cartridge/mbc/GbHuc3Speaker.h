/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstddef>
#include <cstdint>

#include "qnemu/sound/SoundSourceInterface.h"

namespace qnemu
{

/**
 * HuC-3 on-cartridge piezo speaker / tone generator.
 *
 * The HuC-3 MCU drives the cartridge transducer directly through an 8-level
 * resistor ladder; the exact internal ROM tone programs are undocumented.
 * This implementation synthesizes the four selectable built-in tones
 * described by Pan Docs (old cellphone ringing, deep beeping, fast long
 * beeping and "bing bong") as square-wave patterns clocked per T-cycle.
 *
 * `step()` is called once per CPU T-cycle by GbHuc3, which also owns the
 * playback lifetime through the semaphore busy state.  GbApu samples
 * `sampleLevel()` once per T-cycle and mixes it into the host stream.
 */
class GbHuc3Speaker : public SoundSourceInterface
{
public:
    static constexpr uint8_t toneCount = 4;

    GbHuc3Speaker() = default;
    ~GbHuc3Speaker() override = default;

    /// Start playing one of the four built-in tones (selection is masked to 2 bits).
    void startTone(uint8_t selection);
    void stop();
    void reset();

    /// Advance the waveform by one CPU T-cycle.
    void step();

    bool isPlaying() const override { return active_; }
    double sampleLevel() const override { return level_; }

    uint8_t currentTone() const { return tone_; }

    struct ToneSegment
    {
        uint32_t cycles;
        double frequency;
        double startAmplitude;
        double endAmplitude;
    };

private:
    struct ToneProgram
    {
        const ToneSegment* segments;
        std::size_t count;
    };

    static ToneProgram programFor(uint8_t selection);
    void beginSegment();

    ToneProgram program_ {nullptr, 0};
    std::size_t segmentIndex_ = 0;
    uint32_t segmentCycles_ = 0;
    uint32_t cyclesElapsed_ = 0;
    uint32_t cyclesRemaining_ = 0;
    uint32_t phaseAccumulator_ = 0;
    uint32_t phaseStep_ = 0;
    double segmentStartAmplitude_ = 0;
    double segmentEndAmplitude_ = 0;
    double level_ = 0;
    uint8_t tone_ = 0;
    bool active_ = false;
};

}  // namespace qnemu
