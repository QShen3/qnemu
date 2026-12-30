/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/fc/ppu/NesPalette.h"

#include <algorithm>
#include <array>

namespace qnemu
{

namespace
{

// 2C02 US reference palette (pally --skip-plot -cld -phd 4 -blp 7.5 -e).
constexpr std::array<uint32_t, 64> NtscPalette = {
    0xFF575757, 0xFF000C8E, 0xFF0800A6, 0xFF340096, 0xFF550061, 0xFF630015,
    0xFF5A0000, 0xFF3C0E00, 0xFF112800, 0xFF003B00, 0xFF004200, 0xFF003A05,
    0xFF002652, 0xFF000000, 0xFF000000, 0xFF000000,
    0xFFA5A5A5, 0xFF0041D9, 0xFF2F1EFF, 0xFF6704F2, 0xFF9400B4, 0xFFAA0057,
    0xFFA31800, 0xFF803900, 0xFF4B5B00, 0xFF137600, 0xFF008100, 0xFF007923,
    0xFF006288, 0xFF000000, 0xFF000000, 0xFF000000,
    0xFFFFFFFF, 0xFF4A9FFF, 0xFF797EFF, 0xFFAF63FF, 0xFFDD55FF, 0xFFF757C2,
    0xFFF76A63, 0xFFDC8810, 0xFFAEA900, 0xFF78C400, 0xFF4AD211, 0xFF2FCF64,
    0xFF2FBDC4, 0xFF414141, 0xFF000000, 0xFF000000,
    0xFFFFFFFF, 0xFFB9DDFF, 0xFFCAD1FF, 0xFFDEC6FF, 0xFFF0C0FF, 0xFFFCC0EE,
    0xFFFDC6CA, 0xFFF5D0AA, 0xFFE4DD95, 0xFFD0E892, 0xFFBDEEA2, 0xFFB2EEC0,
    0xFFB0E8E3, 0xFFB3B3B3, 0xFF000000, 0xFF000000,
};

// 2C07 PAL reference palette (pally --skip-plot -cld -ppu 2C07 -phd 4
// --delay-line-filter -e).
constexpr std::array<uint32_t, 64> PalPalette = {
    0xFF626262, 0xFF002365, 0xFF0D107F, 0xFF2B017F, 0xFF450065, 0xFF540037,
    0xFF540501, 0xFF451500, 0xFF2B2800, 0xFF0D3700, 0xFF003F00, 0xFF003E01,
    0xFF003337, 0xFF000000, 0xFF000000, 0xFF000000,
    0xFFABABAB, 0xFF1151AA, 0xFF3438CE, 0xFF5C23CE, 0xFF7F19AA, 0xFF931A6C,
    0xFF932824, 0xFF7F3F00, 0xFF5C5800, 0xFF346C00, 0xFF117700, 0xFF007524,
    0xFF00676C, 0xFF000000, 0xFF000000, 0xFF000000,
    0xFFFFFFFF, 0xFF61A1FB, 0xFF8489FF, 0xFFAD74FF, 0xFFD069FB, 0xFFE46BBC,
    0xFFE47974, 0xFFD08F36, 0xFFADA812, 0xFF84BD12, 0xFF61C836, 0xFF4DC674,
    0xFF4DB8BC, 0xFF4E4E4E, 0xFF000000, 0xFF000000,
    0xFFFFFFFF, 0xFFC4DDFF, 0xFFD1D3FF, 0xFFE1CBFF, 0xFFEFC7FF, 0xFFF7C8E7,
    0xFFF7CDCB, 0xFFEFD6B3, 0xFFE1DFA5, 0xFFD1E7A5, 0xFFC4ECB3, 0xFFBCEBCB,
    0xFFBCE5E7, 0xFFB8B8B8, 0xFF000000, 0xFF000000,
};

}  // namespace

uint32_t nesPaletteColor(uint8_t colorIndex, FcRegion region)
{
    const uint8_t index = static_cast<uint8_t>(colorIndex & 0x3F);
    return region == FcRegion::pal ? PalPalette[index] : NtscPalette[index];
}

uint32_t nesRenderColor(uint8_t colorIndex, FcRegion region, bool grayscale,
    uint8_t emphasis)
{
    // Greyscale masks the hue bits, yielding the $x0 entry of the same value.
    const uint8_t color = grayscale
        ? static_cast<uint8_t>(colorIndex & 0x30)
        : static_cast<uint8_t>(colorIndex & 0x3F);
    const uint32_t rgb = nesPaletteColor(color, region);

    bool emphasizeRed = (emphasis & 0x01) != 0;
    bool emphasizeGreen = (emphasis & 0x02) != 0;
    const bool emphasizeBlue = (emphasis & 0x04) != 0;
    if (region == FcRegion::pal) {
        // PAL swaps the red and green emphasis bits.
        std::swap(emphasizeRed, emphasizeGreen);
    }

    double redFactor = 1.0;
    double greenFactor = 1.0;
    double blueFactor = 1.0;
    if (emphasizeRed) {
        greenFactor = 0.75;
        blueFactor = 0.75;
    }
    if (emphasizeGreen) {
        redFactor = 0.75;
        blueFactor = 0.75;
    }
    if (emphasizeBlue) {
        redFactor = 0.75;
        greenFactor = 0.75;
    }

    const uint8_t red = static_cast<uint8_t>(
        ((rgb >> 16) & 0xFFU) * redFactor);
    const uint8_t green = static_cast<uint8_t>(
        ((rgb >> 8) & 0xFFU) * greenFactor);
    const uint8_t blue = static_cast<uint8_t>(
        (rgb & 0xFFU) * blueFactor);
    return 0xFF000000U | (static_cast<uint32_t>(red) << 16)
        | (static_cast<uint32_t>(green) << 8) | blue;
}

}  // namespace qnemu
