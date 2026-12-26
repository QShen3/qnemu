/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/fc/cartridge/NesHeader.h"

#include <limits>
#include <stdexcept>
#include <string>

namespace qnemu
{

namespace
{

constexpr uint32_t PrgUnit = 16 * 1024;
constexpr uint32_t ChrUnit = 8 * 1024;

/// NES 2.0 ROM size from the low byte (byte 4/5) and the high nibble of
/// byte 9.  When the nibble is $F the low byte is an exponent-multiplier
/// pair instead: EEEE EEMM -> 2^E * (MM * 2 + 1) bytes.
uint32_t nes2RomSize(uint8_t low, uint8_t highNibble, uint32_t unitSize,
    const char* name)
{
    uint64_t size = 0;
    if (highNibble == 0x0F) {
        const uint32_t exponent = static_cast<uint32_t>(low) >> 2;
        const uint32_t multiplier =
            (static_cast<uint32_t>(low) & 0x03U) * 2U + 1U;
        if (exponent >= 32
            || (uint64_t {1} << exponent) * multiplier
                > std::numeric_limits<uint32_t>::max()) {
            throw std::runtime_error(std::string("FC header declares an unsupported ")
                + name + " size");
        }
        size = (uint64_t {1} << exponent) * multiplier;
    } else {
        const uint64_t units = (static_cast<uint64_t>(highNibble) << 8) | low;
        size = units * unitSize;
    }
    if (size > std::numeric_limits<uint32_t>::max()) {
        throw std::runtime_error(std::string("FC header declares an unsupported ")
            + name + " size");
    }
    return static_cast<uint32_t>(size);
}

/// NES 2.0 RAM size from a shift count; zero means "none declared".
uint32_t nes2RamSize(uint8_t shift)
{
    return shift == 0 ? 0U : 64U << shift;
}

}  // namespace

bool hasNesMagic(const uint8_t* data, std::size_t size)
{
    return data != nullptr && size >= 4 && data[0] == 0x4E && data[1] == 0x45
        && data[2] == 0x53 && data[3] == 0x1A;
}

NesHeader parseNesHeader(const uint8_t* data, std::size_t imageSize)
{
    if (data == nullptr || imageSize < NesHeader::Size) {
        throw std::runtime_error("FC image is too small to contain an iNES header");
    }
    if (!hasNesMagic(data, imageSize)) {
        throw std::runtime_error("Not an FC image (missing NES\\x1A iNES magic)");
    }

    const uint8_t flags6 = data[6];
    const uint8_t flags7 = data[7];

    NesHeader header;
    header.nes2 = (flags7 & 0x0C) == 0x08;
    header.trainer = (flags6 & 0x04) != 0;
    header.battery = (flags6 & 0x02) != 0;
    if ((flags6 & 0x08) != 0) {
        header.mirroring = NesMirroring::fourScreen;
    } else if ((flags6 & 0x01) != 0) {
        header.mirroring = NesMirroring::vertical;
    }
    header.consoleType = flags7 & 0x03;

    uint32_t mapper = static_cast<uint32_t>(flags6 >> 4) | static_cast<uint32_t>(flags7 & 0xF0);
    if (header.nes2) {
        mapper |= static_cast<uint32_t>(data[8] & 0x0F) << 8;
        header.subMapper = static_cast<uint8_t>((data[8] >> 4) & 0x0F);
        header.prgRomSize = nes2RomSize(data[4],
            static_cast<uint8_t>(data[9] & 0x0F), PrgUnit, "PRG-ROM");
        header.chrRomSize = nes2RomSize(data[5],
            static_cast<uint8_t>((data[9] >> 4) & 0x0F), ChrUnit, "CHR-ROM");
        header.prgRamSize = nes2RamSize(static_cast<uint8_t>(data[10] & 0x0F));
        header.prgNvRamSize = nes2RamSize(static_cast<uint8_t>((data[10] >> 4) & 0x0F));
        header.chrRamSize = nes2RamSize(static_cast<uint8_t>(data[11] & 0x0F));
        header.chrNvRamSize = nes2RamSize(static_cast<uint8_t>((data[11] >> 4) & 0x0F));
        switch (data[12] & 0x03) {
        case 0:
            header.tvSystem = NesTvSystem::ntsc;
            break;
        case 1:
            header.tvSystem = NesTvSystem::pal;
            break;
        case 2:
            header.tvSystem = NesTvSystem::multiRegion;
            break;
        default:
            header.tvSystem = NesTvSystem::dendy;
            break;
        }
        header.miscRomCount = data[14] & 0x03;
        header.defaultExpansionDevice = data[15];
        // Battery-backed RAM declared through NES 2.0 sizes implies a battery
        // even when the iNES battery bit is clear.
        header.battery = header.battery || header.prgNvRamSize > 0 || header.chrNvRamSize > 0;
    } else {
        header.prgRomSize = static_cast<uint32_t>(data[4]) * PrgUnit;
        header.chrRomSize = static_cast<uint32_t>(data[5]) * ChrUnit;
        header.prgRamSize = static_cast<uint32_t>(data[8]) * ChrUnit;
        // Byte 10 only carries unofficial TV-system / PRG-RAM-present / bus-
        // conflict flags, not RAM sizes; CHR-RAM is implied by CHR-ROM size 0.
        // A byte 9 with any reserved bit set is a dirty header; its TV system
        // bit cannot be trusted.
        header.tvSystem = (data[9] & 0xFE) == 0
            ? ((data[9] & 0x01) != 0 ? NesTvSystem::pal : NesTvSystem::ntsc)
            : NesTvSystem::unknown;
    }
    header.mapper = static_cast<uint16_t>(mapper);

    if (header.prgRomSize == 0) {
        throw std::runtime_error("FC header declares no PRG-ROM");
    }

    header.prgRomOffset =
        static_cast<uint32_t>(NesHeader::Size) + (header.trainer ? NesHeader::TrainerSize : 0U);
    header.chrRomOffset = header.prgRomOffset + header.prgRomSize;
    header.expectedSize = static_cast<uint64_t>(header.chrRomOffset) + header.chrRomSize;

    if (imageSize < header.expectedSize) {
        throw std::runtime_error("FC image is truncated: header declares "
            + std::to_string(header.expectedSize) + " bytes, file has "
            + std::to_string(imageSize));
    }
    // NES 2.0 images with miscellaneous ROMs keep storing them after CHR-ROM;
    // that region has no size encoded in the header, so only flag it when no
    // misc ROMs are declared.
    if (header.miscRomCount == 0) {
        header.trailingBytes = imageSize - header.expectedSize;
    }
    return header;
}

}  // namespace qnemu
