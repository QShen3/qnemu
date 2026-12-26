/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/core/CompositeRomInspector.h"

#include <algorithm>
#include <cctype>
#include <utility>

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

RomProbeResult unsupportedProbe(std::string_view extension)
{
    RomProbeResult result;
    result.error = "Unsupported ROM type: "
        + (extension.empty() ? std::string("(unknown)") : lowercase(extension));
    return result;
}

}  // namespace

std::string romExtensionOf(std::string_view path)
{
    const std::size_t separator = path.find_last_of("/\\");
    const std::string_view name =
        separator == std::string_view::npos ? path : path.substr(separator + 1);
    const std::size_t dot = name.find_last_of('.');
    if (dot == std::string_view::npos || dot + 1 >= name.size()) {
        return {};
    }
    return lowercase(name.substr(dot + 1));
}

CompositeRomInspector::CompositeRomInspector(
    std::vector<std::unique_ptr<RomInspector>> inspectors) :
    inspectors_(std::move(inspectors))
{
}

void CompositeRomInspector::add(std::unique_ptr<RomInspector> inspector)
{
    if (inspector) {
        inspectors_.push_back(std::move(inspector));
    }
}

const RomInspector* CompositeRomInspector::inspectorForExtension(
    std::string_view extension) const
{
    const std::string lower = lowercase(extension);
    if (lower.empty()) {
        return nullptr;
    }
    for (const auto& inspector : inspectors_) {
        if (inspector->supportsExtension(lower)) {
            return inspector.get();
        }
    }
    return nullptr;
}

std::vector<std::string> CompositeRomInspector::extensions() const
{
    std::vector<std::string> result;
    for (const auto& inspector : inspectors_) {
        for (const std::string& extension : inspector->extensions()) {
            const std::string lower = lowercase(extension);
            if (std::find(result.begin(), result.end(), lower) == result.end()) {
                result.push_back(lower);
            }
        }
    }
    return result;
}

bool CompositeRomInspector::supportsExtension(std::string_view extension) const
{
    return inspectorForExtension(extension) != nullptr;
}

PlatformId CompositeRomInspector::platformForExtension(std::string_view extension) const
{
    const RomInspector* inspector = inspectorForExtension(extension);
    if (inspector != nullptr) {
        return inspector->platformForExtension(extension);
    }
    // Unreadable or unknown files still need a home in the library; keep the
    // historical behaviour of falling back to the first registered console.
    return inspectors_.empty() ? PlatformId::gameBoy
                               : inspectors_.front()->platformForExtension(extension);
}

bool CompositeRomInspector::matchesBuffer(const std::vector<uint8_t>& data) const
{
    return std::any_of(inspectors_.begin(), inspectors_.end(),
        [&data](const std::unique_ptr<RomInspector>& inspector) {
            return inspector->matchesBuffer(data);
        });
}

RomProbeResult CompositeRomInspector::inspectFile(const std::string& path) const
{
    const std::string extension = romExtensionOf(path);
    const RomInspector* inspector = inspectorForExtension(extension);
    if (inspector == nullptr) {
        return unsupportedProbe(extension);
    }
    return inspector->inspectFile(path);
}

RomProbeResult CompositeRomInspector::inspectBuffer(
    const std::vector<uint8_t>& data) const
{
    // A strict signature decides first; otherwise the first inspector that
    // accepts the buffer wins, which keeps lenient readers (the Game Boy
    // header parser) working for images without a usable file name.
    for (const auto& inspector : inspectors_) {
        if (inspector->matchesBuffer(data)) {
            return inspector->inspectBuffer(data);
        }
    }

    RomProbeResult last;
    bool attempted = false;
    for (const auto& inspector : inspectors_) {
        RomProbeResult probe = inspector->inspectBuffer(data);
        if (probe.valid) {
            return probe;
        }
        last = std::move(probe);
        attempted = true;
    }
    return attempted ? last : unsupportedProbe({});
}

RomProbeResult CompositeRomInspector::inspectNamedBuffer(std::string_view fileName,
    const std::vector<uint8_t>& data) const
{
    const RomInspector* inspector = inspectorForExtension(romExtensionOf(fileName));
    if (inspector != nullptr) {
        return inspector->inspectBuffer(data);
    }
    return inspectBuffer(data);
}

}  // namespace qnemu
