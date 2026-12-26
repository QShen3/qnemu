/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace qnemu
{

/// Nametable mirroring requested by the cartridge header.  Single-screen
/// mirroring is a mapper feature and therefore not part of the header.
enum class NesMirroring : uint8_t
{
    horizontal,
    vertical,
    fourScreen,
};

/// TV system declared by the header.  Dendy is recognised but not emulated.
enum class NesTvSystem : uint8_t
{
    unknown,
    ntsc,
    pal,
    multiRegion,
    dendy,
};

/**
 * Parsed iNES / NES 2.0 header.
 *
 * Sizes are in bytes and offsets are relative to the start of the image.
 * RAM sizes are only what the header declares: zero means "unspecified", and
 * the cartridge layer applies mapper defaults on top.
 */
struct NesHeader
{
    static constexpr std::size_t Size = 16;
    static constexpr std::size_t TrainerSize = 512;

    bool nes2 = false;
    bool trainer = false;
    bool battery = false;
    NesMirroring mirroring = NesMirroring::horizontal;
    NesTvSystem tvSystem = NesTvSystem::unknown;
    uint16_t mapper = 0;
    uint8_t subMapper = 0;
    uint8_t consoleType = 0;
    uint8_t defaultExpansionDevice = 0;
    uint8_t miscRomCount = 0;
    uint32_t prgRomSize = 0;
    uint32_t chrRomSize = 0;
    uint32_t prgRamSize = 0;
    uint32_t prgNvRamSize = 0;
    uint32_t chrRamSize = 0;
    uint32_t chrNvRamSize = 0;
    uint32_t prgRomOffset = Size;
    uint32_t chrRomOffset = 0;
    uint64_t expectedSize = 0;
    uint64_t trailingBytes = 0;
};

/// True when the buffer starts with the "NES\x1A" iNES magic.
bool hasNesMagic(const uint8_t* data, std::size_t size);

/// Parses and validates an iNES / NES 2.0 header against the whole image
/// size.  Throws std::runtime_error with a readable reason for bad images.
NesHeader parseNesHeader(const uint8_t* data, std::size_t imageSize);

}  // namespace qnemu
