/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/fc/cartridge/NesRomInspector.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <exception>
#include <fstream>
#include <stdexcept>
#include <string>

#include "qnemu/fc/cartridge/NesHeader.h"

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

RomProbeResult fcMetadata()
{
    RomProbeResult result;
    result.valid = true;
    result.metadata.platform = PlatformId::familyComputer;
    // An iNES header carries no title, publisher or release region.  The
    // library falls back to the file name, and the built-in database fills in
    // the rest; the header's TV system is a timing property, not a region.
    result.metadata.publisher = "Unknown";
    result.metadata.region = "Unknown";
    return result;
}

RomProbeResult failedProbe(const std::exception& error)
{
    RomProbeResult result;
    result.error = error.what();
    return result;
}

}  // namespace

std::vector<std::string> NesRomInspector::extensions() const
{
    return {"nes"};
}

bool NesRomInspector::supportsExtension(std::string_view extension) const
{
    return lowercase(extension) == "nes";
}

PlatformId NesRomInspector::platformForExtension(std::string_view /*extension*/) const
{
    return PlatformId::familyComputer;
}

bool NesRomInspector::matchesBuffer(const std::vector<uint8_t>& data) const
{
    return hasNesMagic(data.data(), data.size());
}

RomProbeResult NesRomInspector::inspectFile(const std::string& path) const
{
    try {
        std::ifstream input(path, std::ios::in | std::ios::binary);
        if (!input.is_open()) {
            throw std::runtime_error("Cannot open ROM file: " + path);
        }

        // Only the header is read; the file size comes from a seek so the
        // library scan does not pull whole images into memory.
        std::array<uint8_t, NesHeader::Size> headerBytes {};
        input.read(reinterpret_cast<char*>(headerBytes.data()),
            static_cast<std::streamsize>(headerBytes.size()));
        if (input.gcount() != static_cast<std::streamsize>(headerBytes.size())) {
            throw std::runtime_error("FC image is too small to contain an iNES header");
        }

        input.seekg(0, std::ios::end);
        const std::streamoff fileSize = input.tellg();
        if (fileSize < 0) {
            throw std::runtime_error("Cannot determine the size of ROM file: " + path);
        }

        parseNesHeader(headerBytes.data(), static_cast<std::size_t>(fileSize));
        return fcMetadata();
    } catch (const std::exception& error) {
        return failedProbe(error);
    }
}

RomProbeResult NesRomInspector::inspectBuffer(const std::vector<uint8_t>& data) const
{
    try {
        parseNesHeader(data.data(), data.size());
        return fcMetadata();
    } catch (const std::exception& error) {
        return failedProbe(error);
    }
}

std::unique_ptr<RomInspector> createNesRomInspector()
{
    return std::make_unique<NesRomInspector>();
}

}  // namespace qnemu
