/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "qnemu/gb/cartridge/mbc/GbMbcInterface.h"
#include "qnemu/gb/const.h"

namespace qnemu
{

/**
 * MMM01: multi-game compilation mapper (up to 8 MiB ROM and 128 KiB RAM).
 *
 * The cartridge powers up in "unmapped" mode, where the last 32 KiB of the
 * ROM (the menu program) are visible at 0000-7FFF.  The menu programs the
 * extended banking registers and sets Mapping Enable (bit 6 of the
 * 0000-1FFF register) to enter "mapped" mode, after which the chip behaves
 * like an MBC1 for the selected game.  ROM and RAM bank registers can be
 * masked so their upper bits act as game-selection bits.
 */
class GbMmm01 : public GbMbcInterface
{
public:
    static constexpr uint16_t ramEnableAddress = 0x0000;
    static constexpr uint16_t romBankNumberAddress = 0x2000;
    static constexpr uint16_t ramBankNumberAddress = 0x4000;
    static constexpr uint16_t bankingModeSelectAddress = 0x6000;
    static constexpr uint16_t externalRamStart = 0xA000;
    static constexpr uint16_t externalRamEnd = 0xBFFF;

    GbMmm01() = delete;
    GbMmm01(std::vector<std::array<uint8_t, RomBankSize>>&& romBanks,
        std::vector<std::array<uint8_t, RamBankSize>>&& ramBanks, uint8_t type);
    ~GbMmm01() override = default;

    uint8_t read(uint16_t address) const override;
    void write(uint16_t address, const uint8_t value) override;
    void reset() override;

    bool hasBattery() const override;
    std::size_t ramSize() const override;
    std::vector<uint8_t> dumpRam() const override;
    void loadRam(const std::vector<uint8_t>& data) override;

private:
    std::size_t getRomBank0Number() const;
    std::size_t getRomBank1Number() const;
    std::size_t getRamBankNumber() const;
    uint8_t effectiveRomBankLow() const;

    std::vector<std::array<uint8_t, RomBankSize>> romBanks;
    std::vector<std::array<uint8_t, RamBankSize>> ramBanks;
    uint8_t type;

    bool ramEnabled = false;
    bool mapped = false;
    uint8_t ramBankMask = 0;
    uint8_t romBankLow = 0;
    uint8_t romBankMid = 0;
    uint8_t ramBankLow = 0;
    uint8_t ramBankHigh = 0;
    uint8_t romBankHigh = 0;
    bool modeWriteLock = false;
    uint8_t mode = 0;
    uint8_t romBankMask = 0;
    bool multiplex = false;
};

}  // namespace qnemu
