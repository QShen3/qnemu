/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <string>

#include "qnemu/core/PlatformId.h"

namespace qnemu
{

/**
 * Platform-neutral metadata read from a ROM by a RomInspector.
 *
 * Console-specific launch details (mapper type, CGB flags, cartridge
 * peripherals) stay inside the console's own header/session layer.
 */
struct RomMetadata
{
    PlatformId platform = PlatformId::gameBoy;
    std::string title;
    std::string publisher;
    std::string region;
};

}  // namespace qnemu
