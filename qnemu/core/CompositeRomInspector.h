/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "qnemu/core/RomInspector.h"

namespace qnemu
{

/// Lowercase extension (without the dot) of the last path component, or an
/// empty string when the path has none.
std::string romExtensionOf(std::string_view path);

/**
 * Routes ROM inspection to the platform inspector that claims the file's
 * extension.
 *
 * The library and the session host stay console-neutral: they only ever see
 * one RomInspector, while each console registers its own implementation here.
 * The composite is immutable after construction, so worker threads can read it
 * without locking.
 */
class CompositeRomInspector final : public RomInspector
{
public:
    CompositeRomInspector() = default;
    explicit CompositeRomInspector(std::vector<std::unique_ptr<RomInspector>> inspectors);

    void add(std::unique_ptr<RomInspector> inspector);

    /// The inspector that claims `extension` (case-insensitive), or nullptr.
    const RomInspector* inspectorForExtension(std::string_view extension) const;

    std::vector<std::string> extensions() const override;
    bool supportsExtension(std::string_view extension) const override;
    PlatformId platformForExtension(std::string_view extension) const override;
    bool matchesBuffer(const std::vector<uint8_t>& data) const override;
    RomProbeResult inspectFile(const std::string& path) const override;
    RomProbeResult inspectBuffer(const std::vector<uint8_t>& data) const override;

    /// Routes by the extension of `fileName` (an archive entry, for example),
    /// falling back to content sniffing when the name carries none.
    RomProbeResult inspectNamedBuffer(std::string_view fileName,
        const std::vector<uint8_t>& data) const;

private:
    std::vector<std::unique_ptr<RomInspector>> inspectors_;
};

}  // namespace qnemu
