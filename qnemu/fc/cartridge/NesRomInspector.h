/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <memory>

#include "qnemu/core/RomInspector.h"

namespace qnemu
{

/// Reads iNES / NES 2.0 headers for the FC (NES) library.
class NesRomInspector final : public RomInspector
{
public:
    std::vector<std::string> extensions() const override;
    bool supportsExtension(std::string_view extension) const override;
    PlatformId platformForExtension(std::string_view extension) const override;
    bool matchesBuffer(const std::vector<uint8_t>& data) const override;
    RomProbeResult inspectFile(const std::string& path) const override;
    RomProbeResult inspectBuffer(const std::vector<uint8_t>& data) const override;
};

/// Inspector used by the FC (NES) library.
std::unique_ptr<RomInspector> createNesRomInspector();

}  // namespace qnemu
