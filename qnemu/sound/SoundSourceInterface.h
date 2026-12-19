/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

namespace qnemu
{

/**
 * Optional mono audio source mixed by GbApu alongside the four APU channels.
 *
 * The source is sampled once per CPU T-cycle; `sampleLevel()` returns the
 * instantaneous signed level in [-1, 1].  Cartridge-owned transducers such
 * as the HuC-3 speaker use this so their sound stays synchronized with the
 * emulated clock and mixes into the same host audio stream.
 */
class SoundSourceInterface
{
public:
    virtual ~SoundSourceInterface() = default;

    virtual bool isPlaying() const = 0;
    virtual double sampleLevel() const = 0;
};

}  // namespace qnemu
