/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <memory>

#include "qnemu/core/RomInspector.h"

namespace qnemu
{

/// Reads Game Boy / Game Boy Color cartridge headers for the library.
class GbRomInspector final : public RomInspector
{
public:
    std::vector<std::string> extensions() const override;
    bool supportsExtension(std::string_view extension) const override;
    PlatformId platformForExtension(std::string_view extension) const override;
    RomProbeResult inspectFile(const std::string& path) const override;
    RomProbeResult inspectBuffer(const std::vector<uint8_t>& data) const override;
};

/// Default inspector used by the current GB/GBC library.
std::unique_ptr<RomInspector> createGbRomInspector();

}  // namespace qnemu
