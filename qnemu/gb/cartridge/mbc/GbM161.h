/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "qnemu/gb/cartridge/mbc/GbMbcInterface.h"
#include "qnemu/gb/const.h"

namespace qnemu
{

/**
 * M161: Mani's multi-cart mapper (up to eight 32 KiB banks, no SRAM).
 *
 * A 74HC161A latch captures the low three data bits on the first write to
 * 0000-7FFF, mapping the selected 32 KiB bank over the whole ROM window.
 * The fourth latch bit is tied high, which locks the register, so all later
 * writes are ignored until the console is powered off or reset.  The mapper
 * has no cartridge RAM or battery.
 */
class GbM161 : public GbMbcInterface
{
public:
    static constexpr uint16_t romBankNumberAddress = 0x0000;
    static constexpr uint16_t romBankNumberEndAddress = 0x7FFF;

    GbM161() = delete;
    GbM161(std::vector<std::array<uint8_t, RomBankSize>>&& romBanks,
        std::vector<std::array<uint8_t, RamBankSize>>&& ramBanks, uint8_t type);
    ~GbM161() override = default;

    uint8_t read(uint16_t address) const override;
    void write(uint16_t address, const uint8_t value) override;
    void reset() override;

private:
    std::vector<std::array<uint8_t, RomBankSize>> romBanks;
    uint8_t romBank = 0;
    bool bankLocked = false;
};

}  // namespace qnemu
