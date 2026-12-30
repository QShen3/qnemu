/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

#include "qnemu/fc/cartridge/NesHeader.h"

namespace qnemu
{

/// TV system a Family Computer / NES runs with.  Dendy is intentionally not
/// modeled; headers that request it are treated as PAL.
enum class FcRegion : uint8_t
{
    ntsc,
    pal,
};

inline constexpr double fcFrameRate(FcRegion region)
{
    return region == FcRegion::pal ? 50.0070 : 60.0988;
}

inline constexpr const char* fcRegionKey(FcRegion region)
{
    return region == FcRegion::pal ? "pal" : "ntsc";
}

/// Parses the CLI/settings override tokens.  "fc" and "auto" select the
/// automatic header-based decision and therefore return nullopt.
std::optional<FcRegion> fcRegionFromString(std::string_view value);

/**
 * Chooses the timing region for a cartridge.
 *
 * Precedence: explicit launch override -> settings preference -> header.
 * A NES 2.0 header declaring a PAL or Dendy system runs with PAL timing;
 * NTSC, multi-region, unknown and plain iNES headers default to NTSC.
 */
FcRegion resolveFcRegion(const NesHeader& header,
    std::string_view preference = {},
    std::string_view overrideValue = {});

}  // namespace qnemu
