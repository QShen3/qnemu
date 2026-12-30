/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "qnemu/fc/cartridge/NesHeader.h"
#include "qnemu/fc/cartridge/NesMapper.h"

namespace qnemu
{

/**
 * Mapper 0 (NROM): 16 or 32 KiB PRG-ROM mirrored at $8000-$FFFF, 8 KiB
 * CHR-ROM or CHR-RAM at the PPU pattern tables, 8 KiB PRG-RAM at $6000 and
 * fixed horizontal / vertical / four-screen nametable mirroring.
 */
class NesNrom final : public NesMapper
{
public:
    NesNrom(const NesHeader& header, std::vector<uint8_t> prgRom,
        std::vector<uint8_t> chrRom);

    uint16_t mapperNumber() const override { return 0; }

    void reset() override;

    uint8_t prgRead(uint16_t address) override;
    void prgWrite(uint16_t address, uint8_t value) override;

    uint8_t chrRead(uint16_t address) override;
    void chrWrite(uint16_t address, uint8_t value) override;

    uint8_t nametableRead(uint16_t address) override;
    void nametableWrite(uint16_t address, uint8_t value) override;

    bool hasBattery() const override { return header_.battery; }
    std::size_t ramSize() const override { return prgRam_.size(); }
    std::vector<uint8_t> dumpRam() const override { return prgRam_; }
    void loadRam(const std::vector<uint8_t>& data) override;

private:
    uint16_t nametableIndex(uint16_t address) const;

    NesHeader header_;
    std::vector<uint8_t> prgRom_;
    std::vector<uint8_t> chrRom_;
    std::vector<uint8_t> chrRam_;
    std::vector<uint8_t> prgRam_;
    std::array<uint8_t, 0x1000> vram_ {};
};

}  // namespace qnemu
