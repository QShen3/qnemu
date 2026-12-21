/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/gb/cartridge/GbRomInspector.h"

#include <algorithm>
#include <cctype>
#include <exception>
#include <utility>

#include "qnemu/gb/cartridge/GbCartridge.h"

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

RomProbeResult metadataFromHeader(const GbCartridgeHeader& header)
{
    RomProbeResult result;
    result.valid = true;
    result.metadata.platform =
        header.cgbOnly ? PlatformId::gameBoyColor : PlatformId::gameBoy;
    result.metadata.title = header.title;
    result.metadata.publisher = header.publisher;
    result.metadata.region = header.region;
    return result;
}

RomProbeResult failedProbe(const std::exception& error)
{
    RomProbeResult result;
    result.error = error.what();
    return result;
}

}  // namespace

std::vector<std::string> GbRomInspector::extensions() const
{
    return {"gb", "gbc", "sgb"};
}

bool GbRomInspector::supportsExtension(std::string_view extension) const
{
    const std::string lower = lowercase(extension);
    return lower == "gb" || lower == "gbc" || lower == "sgb";
}

PlatformId GbRomInspector::platformForExtension(std::string_view extension) const
{
    // The cartridge header remains authoritative; this is only the fallback
    // for missing or unreadable files.
    return lowercase(extension) == "gbc" ? PlatformId::gameBoyColor
                                          : PlatformId::gameBoy;
}

RomProbeResult GbRomInspector::inspectFile(const std::string& path) const
{
    try {
        return metadataFromHeader(GbCartridge::readHeader(path));
    } catch (const std::exception& error) {
        return failedProbe(error);
    }
}

RomProbeResult GbRomInspector::inspectBuffer(const std::vector<uint8_t>& data) const
{
    try {
        return metadataFromHeader(GbCartridge::readHeader(data));
    } catch (const std::exception& error) {
        return failedProbe(error);
    }
}

std::unique_ptr<RomInspector> createGbRomInspector()
{
    return std::make_unique<GbRomInspector>();
}

}  // namespace qnemu
