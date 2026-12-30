/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/fc/cartridge/mapper/NesNrom.h"

#include <algorithm>
#include <utility>

namespace qnemu
{

namespace
{

constexpr std::size_t PrgRamSize = 0x2000;
constexpr std::size_t ChrRamSize = 0x2000;

}  // namespace

NesNrom::NesNrom(const NesHeader& header, std::vector<uint8_t> prgRom,
    std::vector<uint8_t> chrRom) :
    header_(header),
    prgRom_(std::move(prgRom)),
    chrRom_(std::move(chrRom))
{
    if (header_.chrRomSize == 0 || chrRom_.empty()) {
        const std::size_t declared = header_.chrRamSize > 0 ? header_.chrRamSize : ChrRamSize;
        chrRam_.assign(std::max(declared, ChrRamSize), 0);
    }
    const std::size_t declaredRam = std::max<std::size_t>(header_.prgRamSize,
        header_.prgNvRamSize);
    prgRam_.assign(std::max(declaredRam, PrgRamSize), 0);
}

void NesNrom::reset()
{
}

uint8_t NesNrom::prgRead(uint16_t address)
{
    if (address >= 0x6000 && address < 0x8000) {
        const std::size_t offset = address - 0x6000;
        return offset < prgRam_.size() ? prgRam_[offset] : 0xFF;
    }
    if (!prgRom_.empty() && address >= 0x8000) {
        return prgRom_[(address - 0x8000) % prgRom_.size()];
    }
    return 0xFF;
}

void NesNrom::prgWrite(uint16_t address, uint8_t value)
{
    if (address >= 0x6000 && address < 0x8000) {
        const std::size_t offset = address - 0x6000;
        if (offset < prgRam_.size()) {
            prgRam_[offset] = value;
        }
    }
    // Writes to PRG-ROM are ignored on NROM.
}

uint8_t NesNrom::chrRead(uint16_t address)
{
    const std::size_t offset = address & 0x1FFF;
    if (!chrRom_.empty()) {
        return chrRom_[offset % chrRom_.size()];
    }
    return chrRam_.empty() ? 0xFF : chrRam_[offset % chrRam_.size()];
}

void NesNrom::chrWrite(uint16_t address, uint8_t value)
{
    if (chrRom_.empty() && !chrRam_.empty()) {
        chrRam_[(address & 0x1FFF) % chrRam_.size()] = value;
    }
}

uint8_t NesNrom::nametableRead(uint16_t address)
{
    return vram_[nametableIndex(address)];
}

void NesNrom::nametableWrite(uint16_t address, uint8_t value)
{
    vram_[nametableIndex(address)] = value;
}

void NesNrom::loadRam(const std::vector<uint8_t>& data)
{
    const std::size_t count = std::min(data.size(), prgRam_.size());
    std::copy_n(data.begin(), count, prgRam_.begin());
}

uint16_t NesNrom::nametableIndex(uint16_t address) const
{
    const uint16_t table = (address >> 10) & 0x03;
    uint16_t physical = 0;
    switch (header_.mirroring) {
    case NesMirroring::fourScreen:
        physical = table;
        break;
    case NesMirroring::vertical:
        physical = table & 0x01;
        break;
    case NesMirroring::horizontal:
        physical = (table >> 1) & 0x01;
        break;
    }
    return static_cast<uint16_t>(physical * 0x0400 + (address & 0x03FF));
}

}  // namespace qnemu
