/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "qnemu/gb/const.h"

namespace qnemu
{

/**
 * Shared raw persistence helpers for mappers backed by an array of 8 KiB RAM
 * banks.  SaveManager treats the result as an opaque byte stream; mappers with
 * extra state (MBC6 flash, MBC2 nibbles, MBC7 EEPROM, RTC) still handle those
 * parts themselves.
 */
inline std::size_t ramBanksSize(
    const std::vector<std::array<uint8_t, RamBankSize>>& ramBanks)
{
    return ramBanks.size() * RamBankSize;
}

inline std::vector<uint8_t> dumpRamBanks(
    const std::vector<std::array<uint8_t, RamBankSize>>& ramBanks)
{
    std::vector<uint8_t> data;
    data.reserve(ramBanksSize(ramBanks));
    for (const auto& bank : ramBanks) {
        data.insert(data.end(), bank.begin(), bank.end());
    }
    return data;
}

inline void loadRamBanks(std::vector<std::array<uint8_t, RamBankSize>>& ramBanks,
    const std::vector<uint8_t>& data)
{
    std::size_t offset = 0;
    for (auto& bank : ramBanks) {
        for (auto& byte : bank) {
            byte = offset < data.size() ? data.at(offset++) : 0xFF;
        }
    }
}

}  // namespace qnemu
