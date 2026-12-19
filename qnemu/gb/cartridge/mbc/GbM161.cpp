/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "qnemu/gb/cartridge/mbc/GbM161.h"

namespace qnemu
{

GbM161::GbM161(std::vector<std::array<uint8_t, RomBankSize>>&& romBanks,
        std::vector<std::array<uint8_t, RamBankSize>>&& /*ramBanks*/, uint8_t /*type*/) :
    romBanks(std::move(romBanks))
{
    reset();
}

uint8_t GbM161::read(uint16_t address) const
{
    if (address <= romBankNumberEndAddress) {
        const std::size_t bankPairCount = romBanks.size() / 2;
        if (bankPairCount == 0) {
            return 0xFF;
        }
        const std::size_t selectedBank = (romBank & 0x07) % bankPairCount;
        const std::size_t lowBank = selectedBank * 2;
        if (address <= MemoryRomBank00End) {
            return romBanks.at(lowBank).at(address);
        }
        return romBanks.at(lowBank + 1).at(address - MemoryRomBank01Start);
    }

    if (address >= ExternalRamStart && address <= ExternalRamEnd) {
        return 0xFF;
    }

    assert(false && "Wrong address");
    return 0xFF;
}

void GbM161::write(uint16_t address, const uint8_t value)
{
    if (address <= romBankNumberEndAddress) {
        if (!bankLocked) {
            romBank = static_cast<uint8_t>(value & 0x07);
            bankLocked = true;
        }
        return;
    }

    if (address >= ExternalRamStart && address <= ExternalRamEnd) {
        return;
    }

    assert(false && "Wrong address");
}

void GbM161::reset()
{
    romBank = 0;
    bankLocked = false;
}

}  // namespace qnemu
