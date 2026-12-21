/* 
 *  Copyright [2022] <qazxdrcssc2006@163.com>
 */

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include "qnemu/gb/cartridge/mbc/GbCamera.h"
#include "qnemu/gb/cartridge/mbc/GbCircuitMbc.h"
#include "qnemu/gb/cartridge/mbc/GbHuc1.h"
#include "qnemu/gb/cartridge/mbc/GbHuc3.h"
#include "qnemu/gb/cartridge/mbc/GbM161.h"
#include "qnemu/gb/cartridge/mbc/GbMbc1.h"
#include "qnemu/gb/cartridge/mbc/GbMbc1M.h"
#include "qnemu/gb/cartridge/mbc/GbMbc2.h"
#include "qnemu/gb/cartridge/mbc/GbMbc3.h"
#include "qnemu/gb/cartridge/mbc/GbMbc30.h"
#include "qnemu/gb/cartridge/mbc/GbMbc5.h"
#include "qnemu/gb/cartridge/mbc/GbMbc6.h"
#include "qnemu/gb/cartridge/mbc/GbMbc7.h"
#include "qnemu/gb/cartridge/mbc/GbMmm01.h"
#include "qnemu/gb/cartridge/mbc/GbTama5.h"
#include "qnemu/gb/cartridge/mbc/GbMbcFactory.h"
#include "qnemu/gb/cartridge/mbc/GbMbcInterface.h"
#include "qnemu/gb/const.h"

namespace qnemu
{

namespace
{

bool isMbc1Multicart(const std::vector<std::array<uint8_t, RomBankSize>>& romBanks)
{
    // MBC1M carts are 1 MiB and normally contain another cartridge header
    // (including the Nintendo logo) in bank $10.  Regular 1 MiB MBC1 carts
    // do not.  This is the same heuristic used by other emulators.
    if (romBanks.size() != 64) {
        return false;
    }

    static constexpr uint8_t logoPrefix[] = {
        0xCE, 0xED, 0x66, 0x66, 0xCC, 0x0D, 0x00, 0x0B,
    };
    const auto& bank = romBanks.at(0x10);
    for (std::size_t i = 0; i < sizeof(logoPrefix); ++i) {
        if (bank.at(0x104 + i) != logoPrefix[i]) {
            return false;
        }
    }
    return true;
}

bool hasValidHeaderChecksum(const std::array<uint8_t, RomBankSize>& bank)
{
    uint8_t checksum = 0;
    for (std::size_t i = 0x134; i <= 0x14C; ++i) {
        checksum = static_cast<uint8_t>(checksum - bank.at(i) - 1);
    }
    return bank.at(0x14D) == checksum;
}

bool isM161(const std::vector<std::array<uint8_t, RomBankSize>>& romBanks, uint8_t type)
{
    // M161 has no cartridge type code of its own.  The only known cartridge
    // (Mani 4 in 1) declares type $10 and the title "TETRIS SET".  Also accept
    // generic 2..8 bank images with a plain-ROM header in the second 32 KiB
    // bank, matching the heuristic used by other emulators.
    if (romBanks.size() < 4 || romBanks.size() > 16 || (romBanks.size() % 2) != 0) {
        return false;
    }
    const auto& header = romBanks.front();
    if (header.at(0x149) > 0x02 || !hasValidHeaderChecksum(header)) {
        return false;
    }
    static constexpr std::array<uint8_t, 10> tetrisSetTitle = {
        'T', 'E', 'T', 'R', 'I', 'S', ' ', 'S', 'E', 'T',
    };
    if (std::equal(tetrisSetTitle.begin(), tetrisSetTitle.end(),
            header.begin() + 0x134)) {
        return true;
    }
    if (type != 0x10) {
        return false;
    }
    const auto& secondHeader = romBanks.at(2);
    if (!hasValidHeaderChecksum(secondHeader)) {
        return false;
    }
    const uint8_t secondType = secondHeader.at(0x147);
    return secondType == 0x00 || secondType == 0x08 || secondType == 0x09;
}

}  // namespace

std::unique_ptr<GbMbcInterface> GbMbcFactory::create(std::vector<std::array<uint8_t, RomBankSize>>&& romBanks,
        std::vector<std::array<uint8_t, RamBankSize>>&& ramBanks, uint8_t type) const
{
    std::unique_ptr<GbMbcInterface> mbc;

    if (isM161(romBanks, type)) {
        mbc = std::make_unique<GbM161>(std::move(romBanks), std::move(ramBanks), type);
    } else if (type == 0x0 || type == 0x8 || type == 0x9) {
        mbc = std::make_unique<GbCircuitMbc>(std::move(romBanks), std::move(ramBanks), type);
    } else if (type == 0x1 || type == 0x2 || type == 0x3) {
        if (isMbc1Multicart(romBanks)) {
            mbc = std::make_unique<GbMbc1M>(
                std::move(romBanks), std::move(ramBanks), type);
        } else {
            mbc = std::make_unique<GbMbc1>(
                std::move(romBanks), std::move(ramBanks), type);
        }
    } else if (type == 0x5 || type == 0x6) {
        mbc = std::make_unique<GbMbc2>(std::move(romBanks), std::move(ramBanks), type);
    } else if (type >= 0x0B && type <= 0x0D) {
        mbc = std::make_unique<GbMmm01>(std::move(romBanks), std::move(ramBanks), type);
    } else if (type >= 0x0F && type <= 0x13) {
        // MBC30 is an MBC3 with 64 KiB SRAM (and usually a 4 MiB ROM).
        if (ramBanks.size() == 8 || romBanks.size() == 256) {
            mbc = std::make_unique<GbMbc30>(
                std::move(romBanks), std::move(ramBanks), type);
        } else {
            mbc = std::make_unique<GbMbc3>(
                std::move(romBanks), std::move(ramBanks), type);
        }
    } else if (type >= 0x19 && type <= 0x1E) {
        mbc = std::make_unique<GbMbc5>(std::move(romBanks), std::move(ramBanks), type);
    } else if (type == 0x20) {
        mbc = std::make_unique<GbMbc6>(std::move(romBanks), std::move(ramBanks), type);
    } else if (type == 0x22) {
        mbc = std::make_unique<GbMbc7>(
            std::move(romBanks), std::move(ramBanks), type, accelerometer);
    } else if (type == 0xFC) {
        mbc = std::make_unique<GbCamera>(
            std::move(romBanks), std::move(ramBanks), type, camera);
    } else if (type == 0xFD) {
        mbc = std::make_unique<GbTama5>(
            std::move(romBanks), std::move(ramBanks), type);
    } else if (type == 0xFE) {
        mbc = std::make_unique<GbHuc3>(
            std::move(romBanks), std::move(ramBanks), type, huc3Speaker,
            infraredLink);
    } else if (type == 0xFF) {
        mbc = std::make_unique<GbHuc1>(
            std::move(romBanks), std::move(ramBanks), type, infraredLink);
    } else {
        throw std::runtime_error("This game is not supported!");
    }

    return mbc;
}

}  // namespace qnemu
