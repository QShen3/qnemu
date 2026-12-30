/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace qnemu
{

class SoundSourceInterface;

/**
 * Cartridge mapper contract shared by every FC board.
 *
 * The CPU bus forwards $6000-$FFFF accesses (PRG-ROM, PRG-RAM and mapper
 * registers) and the PPU forwards pattern table / nametable accesses.  A
 * mapper owns any cartridge-side RAM it exposes, including battery-backed
 * PRG-RAM saving through the dumper hooks below.
 */
class NesMapper
{
public:
    virtual ~NesMapper() = default;

    virtual uint16_t mapperNumber() const = 0;

    virtual void reset() = 0;

    virtual uint8_t prgRead(uint16_t address) = 0;
    virtual void prgWrite(uint16_t address, uint8_t value) = 0;

    virtual uint8_t chrRead(uint16_t address) = 0;
    virtual void chrWrite(uint16_t address, uint8_t value) = 0;

    /// PPU nametable space ($2000-$3EFF); the mapper applies mirroring.
    virtual uint8_t nametableRead(uint16_t address) = 0;
    virtual void nametableWrite(uint16_t address, uint8_t value) = 0;

    virtual void cpuCycle() {}
    virtual void ppuAddress(uint16_t /*address*/) {}
    virtual bool irqLine() const { return false; }

    /// Optional expansion audio source (VRC6/VRC7/N163/MMC5/FDS).
    virtual const SoundSourceInterface* audio() const { return nullptr; }

    virtual bool hasBattery() const { return false; }
    virtual std::size_t ramSize() const { return 0; }
    virtual std::vector<uint8_t> dumpRam() const { return {}; }
    virtual void loadRam(const std::vector<uint8_t>& /*data*/) {}
};

}  // namespace qnemu
