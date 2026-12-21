/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace qnemu
{

/**
 * Logical library platform for a ROM.
 *
 * This is a host-side classification separate from the concrete hardware
 * model used to launch it (for example a DMG-only or dual-mode Game Boy
 * cartridge can launch as DMG, SGB or CGB).
 */
enum class PlatformId : uint8_t
{
    gameBoy,
    gameBoyColor,
};

/// Stable lowercase key used in settings and QML, e.g. "gb" or "gbc".
inline constexpr const char* platformKey(PlatformId platform)
{
    switch (platform) {
    case PlatformId::gameBoy:
        return "gb";
    case PlatformId::gameBoyColor:
        return "gbc";
    }
    return "unknown";
}

/// Short display name used by the library badges, e.g. "GB" or "GBC".
inline constexpr const char* platformDisplayName(PlatformId platform)
{
    switch (platform) {
    case PlatformId::gameBoy:
        return "GB";
    case PlatformId::gameBoyColor:
        return "GBC";
    }
    return "Unknown";
}

/// Long display name used by settings and library headings.
inline constexpr const char* platformLongName(PlatformId platform)
{
    switch (platform) {
    case PlatformId::gameBoy:
        return "Game Boy";
    case PlatformId::gameBoyColor:
        return "Game Boy Color";
    }
    return "Unknown";
}

inline constexpr std::array<PlatformId, 2> allPlatformIds()
{
    return {PlatformId::gameBoy, PlatformId::gameBoyColor};
}

inline constexpr std::optional<PlatformId> platformFromKey(std::string_view key)
{
    if (key == "gb") {
        return PlatformId::gameBoy;
    }
    if (key == "gbc") {
        return PlatformId::gameBoyColor;
    }
    return std::nullopt;
}

}  // namespace qnemu
