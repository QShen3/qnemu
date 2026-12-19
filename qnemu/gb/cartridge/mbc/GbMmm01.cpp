/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "qnemu/gb/cartridge/mbc/GbMmm01.h"

namespace qnemu
{

GbMmm01::GbMmm01(std::vector<std::array<uint8_t, RomBankSize>>&& romBanks,
        std::vector<std::array<uint8_t, RamBankSize>>&& ramBanks, uint8_t type) :
    romBanks(std::move(romBanks)),
    ramBanks(std::move(ramBanks)),
    type(type)
{
    GbMmm01::reset();
}

uint8_t GbMmm01::read(uint16_t address) const
{
    if (address <= MemoryRomBank01End) {
        if (romBanks.empty()) {
            return 0xFF;
        }
        if (address <= MemoryRomBank00End) {
            const std::size_t bank = getRomBank0Number() & (romBanks.size() - 1);
            return romBanks.at(bank).at(address);
        }
        const std::size_t bank = getRomBank1Number() & (romBanks.size() - 1);
        return romBanks.at(bank).at(address - MemoryRomBank01Start);
    }

    if (address >= externalRamStart && address <= externalRamEnd) {
        if (!ramEnabled || ramBanks.empty()) {
            return 0xFF;
        }
        const std::size_t bank = getRamBankNumber() & (ramBanks.size() - 1);
        return ramBanks.at(bank).at(address - externalRamStart);
    }

    assert(false && "Wrong address");
    return 0xFF;
}

void GbMmm01::write(uint16_t address, const uint8_t value)
{
    if (address <= MemoryRomBank01End) {
        switch (address & 0x6000) {
        case 0x0000:
            ramEnabled = (value & 0x0F) == 0x0A;
            if (!mapped) {
                ramBankMask = static_cast<uint8_t>((value >> 4) & 0x03);
                if ((value & 0x40) != 0) {
                    mapped = true;
                }
            }
            return;

        case 0x2000:
            if (!mapped) {
                romBankMid = static_cast<uint8_t>((value >> 5) & 0x03);
            }
            // Masked bits are write-protected and keep their value.
            romBankLow = static_cast<uint8_t>((romBankLow & romBankMask)
                | (value & ~romBankMask & 0x1F));
            return;

        case 0x4000:
            // Masked RAM bank bits are write-protected and keep their value.
            ramBankLow = static_cast<uint8_t>((ramBankLow & ramBankMask)
                | (value & ~ramBankMask & 0x03));
            if (!mapped) {
                ramBankHigh = static_cast<uint8_t>((value >> 2) & 0x03);
                romBankHigh = static_cast<uint8_t>((value >> 4) & 0x03);
                modeWriteLock = (value & 0x40) != 0;
            }
            return;

        default:
            if (!modeWriteLock) {
                mode = static_cast<uint8_t>(value & 0x01);
            }
            if (!mapped) {
                romBankMask = static_cast<uint8_t>((value >> 1) & 0x1E);
                multiplex = (value & 0x40) != 0;
            }
            return;
        }
    }

    if (address >= externalRamStart && address <= externalRamEnd) {
        if (!ramEnabled || ramBanks.empty()) {
            return;
        }
        const std::size_t bank = getRamBankNumber() & (ramBanks.size() - 1);
        ramBanks.at(bank).at(address - externalRamStart) = value;
        return;
    }

    assert(false && "Wrong address");
}

void GbMmm01::reset()
{
    ramEnabled = false;
    mapped = false;
    ramBankMask = 0;
    romBankLow = 0;
    romBankMid = 0;
    ramBankLow = 0;
    ramBankHigh = 0;
    romBankHigh = 0;
    modeWriteLock = false;
    mode = 0;
    romBankMask = 0;
    multiplex = false;
}

bool GbMmm01::hasBattery() const
{
    return type == 0x0D;
}

std::size_t GbMmm01::ramSize() const
{
    return ramBanks.size() * RamBankSize;
}

std::vector<uint8_t> GbMmm01::dumpRam() const
{
    std::vector<uint8_t> data;
    data.reserve(ramSize());
    for (const auto& bank : ramBanks) {
        data.insert(data.end(), bank.begin(), bank.end());
    }
    return data;
}

void GbMmm01::loadRam(const std::vector<uint8_t>& data)
{
    std::size_t offset = 0;
    for (auto& bank : ramBanks) {
        for (auto& byte : bank) {
            byte = offset < data.size() ? data.at(offset++) : 0xFF;
        }
    }
}

uint8_t GbMmm01::effectiveRomBankLow() const
{
    // Selecting game ROM bank 0 at 4000-7FFF is remapped to bank 1.  The
    // condition only looks at the unmasked (game-controlled) bits.
    if ((romBankLow & ~romBankMask & 0x1F) == 0) {
        return static_cast<uint8_t>(romBankLow | 0x01);
    }
    return romBankLow;
}

std::size_t GbMmm01::getRomBank0Number() const
{
    if (!mapped) {
        return romBanks.size() >= 2 ? romBanks.size() - 2 : 0;
    }

    const uint8_t low = static_cast<uint8_t>(romBankLow & romBankMask);
    uint8_t mid = romBankMid;
    if (multiplex) {
        mid = mode != 0 ? ramBankLow
                        : static_cast<uint8_t>(ramBankLow & ramBankMask);
    }
    return (static_cast<std::size_t>(romBankHigh) << 7)
        | (static_cast<std::size_t>(mid) << 5)
        | low;
}

std::size_t GbMmm01::getRomBank1Number() const
{
    if (!mapped) {
        return romBanks.empty() ? 0 : romBanks.size() - 1;
    }

    const uint8_t mid = multiplex ? ramBankLow : romBankMid;
    const uint8_t low = effectiveRomBankLow();
    return (static_cast<std::size_t>(romBankHigh) << 7)
        | (static_cast<std::size_t>(mid) << 5)
        | low;
}

std::size_t GbMmm01::getRamBankNumber() const
{
    if (!mapped) {
        return 0;
    }

    if (multiplex) {
        return (static_cast<std::size_t>(ramBankHigh) << 2) | romBankMid;
    }

    const uint8_t low = mode != 0 ? ramBankLow
                                  : static_cast<uint8_t>(ramBankLow & ramBankMask);
    return (static_cast<std::size_t>(ramBankHigh) << 2) | low;
}

}  // namespace qnemu
