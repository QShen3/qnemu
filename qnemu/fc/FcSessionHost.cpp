/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/fc/FcSessionHost.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <stdexcept>
#include <string>
#include <utility>

#include "qnemu/fc/Fc.h"
#include "qnemu/fc/FcRegion.h"
#include "qnemu/fc/cartridge/NesCartridge.h"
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

NesHeader headerForRequest(const SessionLoadRequest& request)
{
    if (request.fromMemory) {
        return parseNesHeader(request.romData.data(), request.romData.size());
    }
    std::ifstream input(request.romPath, std::ios::binary | std::ios::ate);
    if (!input.is_open()) {
        throw std::runtime_error("Cannot open FC ROM file: " + request.romPath);
    }
    const std::streamoff fileSize = input.tellg();
    if (fileSize < 0) {
        throw std::runtime_error("Cannot determine FC ROM size: " + request.romPath);
    }
    std::vector<uint8_t> headerBytes(NesHeader::Size, 0);
    input.seekg(0, std::ios::beg);
    input.read(reinterpret_cast<char*>(headerBytes.data()),
        static_cast<std::streamsize>(headerBytes.size()));
    if (input.gcount() < static_cast<std::streamsize>(headerBytes.size())) {
        throw std::runtime_error("FC image is too small to contain an iNES header");
    }
    return parseNesHeader(headerBytes.data(), static_cast<std::size_t>(fileSize));
}

std::string preferenceValue(const SessionLoadContext& context, const char* key)
{
    const auto it = context.preferences.find(key);
    return it == context.preferences.end() ? std::string() : it->second;
}

}  // namespace

std::vector<std::string> FcSessionHost::romExtensions() const
{
    return {"nes"};
}

std::optional<std::string> FcSessionHost::normalizeLaunchOverride(
    std::string_view value) const
{
    const std::string lower = lowercase(value);
    if (lower == "fc" || lower == "ntsc" || lower == "pal") {
        return lower;
    }
    return std::nullopt;
}

std::vector<std::string> FcSessionHost::launchPreferenceKeys() const
{
    return {"region"};
}

LoadedSession FcSessionHost::load(SessionLoadRequest request,
    const SessionLoadContext& context) const
{
    if (!request.display) {
        throw std::runtime_error("No display attached");
    }

    const NesHeader header = headerForRequest(request);
    const std::string preference = preferenceValue(context, "region");
    const std::string overrideValue = context.launchOverride.value_or(std::string());
    const FcRegion region = resolveFcRegion(header, preference, overrideValue);

    auto session = std::make_unique<Fc>(region, request.display,
        std::move(request.sound), request.input);
    session->setSaveDirectory(request.saveDirectory);
    session->setSoundEnabled(request.soundEnabled);
    if (request.fromMemory) {
        session->loadCartridge(request.romData, request.saveIdentity);
    } else {
        session->loadCartridge(request.romPath.c_str());
    }

    LoadedSession loaded;
    loaded.session = std::move(session);
    loaded.fixedLaunchPlatform = false;
    loaded.cameraActive = false;
    loaded.infraredCapable = false;
    return loaded;
}

std::vector<LoadedSession> FcSessionHost::loadLink(SessionLinkRequest /*request*/) const
{
    throw std::runtime_error("Link Play is not supported for FC (NES)");
}

std::unique_ptr<SessionHost> createFcSessionHost()
{
    return std::make_unique<FcSessionHost>();
}

}  // namespace qnemu
