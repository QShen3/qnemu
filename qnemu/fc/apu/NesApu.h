/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <array>
#include <cstdint>

namespace qnemu
{

/**
 * 2A03 APU register block.
 *
 * Phase 1 only needs the register interface so the CPU bus decodes
 * $4000-$4017 correctly; the five sound channels, frame counter, mixer and
 * sample output are filled in during Phase 2.
 */
class NesApu
{
public:
    NesApu() = default;

    void reset();
    void step();

    /// $4000-$4013 and $4015/$4017 writes (address is the full CPU address).
    void write(uint16_t address, uint8_t value);

    /// $4015 status read; Phase 1 has no active channels or frame IRQ.
    uint8_t readStatus() const;

    bool irqLine() const { return false; }

private:
    std::array<uint8_t, 0x18> registers_ {};
    bool channelEnabled_ = false;
    bool frameIrqInhibit_ = false;
};

}  // namespace qnemu
