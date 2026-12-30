/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstdint>

#include "qnemu/fc/FcRegion.h"

namespace qnemu
{

/// Base RGB color (0xFFRRGGBB) for a 6-bit PPU color index.
uint32_t nesPaletteColor(uint8_t colorIndex, FcRegion region);

/// Applies greyscale, color emphasis and returns 0xFFRRGGBB.
uint32_t nesRenderColor(uint8_t colorIndex, FcRegion region, bool grayscale,
    uint8_t emphasis);

}  // namespace qnemu
