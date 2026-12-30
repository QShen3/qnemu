/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/fc/FcRegion.h"

#include <algorithm>
#include <cctype>
#include <string>

namespace qnemu
{

namespace
{

std::string lowercase(std::string_view value)
{
    std::string result(value);
    std::transform(result.begin(), result.end(), result.begin(),
        [](unsigned char character) {
            return static_cast<char>(std::tolower(character));
        });
    return result;
}

}  // namespace

std::optional<FcRegion> fcRegionFromString(std::string_view value)
{
    const std::string lower = lowercase(value);
    if (lower == "ntsc") {
        return FcRegion::ntsc;
    }
    if (lower == "pal") {
        return FcRegion::pal;
    }
    return std::nullopt;
}

FcRegion resolveFcRegion(const NesHeader& header, std::string_view preference,
    std::string_view overrideValue)
{
    if (const auto overrideRegion = fcRegionFromString(overrideValue)) {
        return *overrideRegion;
    }
    if (const auto preferenceRegion = fcRegionFromString(preference)) {
        return *preferenceRegion;
    }
    switch (header.tvSystem) {
    case NesTvSystem::pal:
    case NesTvSystem::dendy:
        return FcRegion::pal;
    case NesTvSystem::ntsc:
    case NesTvSystem::multiRegion:
    case NesTvSystem::unknown:
        return FcRegion::ntsc;
    }
    return FcRegion::ntsc;
}

}  // namespace qnemu
