/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstdint>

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

/// Short display name used by the library, e.g. "GB" or "GBC".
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

}  // namespace qnemu
