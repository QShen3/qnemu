/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/gb/GbSessionHost.h"

#include <stdexcept>
#include <utility>

#include "qnemu/gb/Gb.h"
#include "qnemu/gb/GbPlatform.h"
#include "qnemu/gb/LaunchPolicy.h"
#include "qnemu/gb/cartridge/GbCartridge.h"
#include "qnemu/gb/infrared/GbLocalInfraredLink.h"
#include "qnemu/gb/serial/GbFourPlayerAdapter.h"
#include "qnemu/gb/serial/GbLocalSerialLink.h"

namespace qnemu
{

namespace
{

GbPlatform selectedPlatform(const GbCartridgeHeader& header,
    const SessionLoadContext& context)
{
    const auto preference = [&context](const char* key) {
        const auto it = context.preferences.find(key);
        return it == context.preferences.end() ? std::string_view()
                                               : std::string_view(it->second);
    };
    const GbPlatform dmgOnly = launchPlatformFromString(preference("dmgOnly"))
                                   .value_or(GbPlatform::gb);
    const GbPlatform dualMode = launchPlatformFromString(preference("dualMode"))
                                    .value_or(GbPlatform::gbc);
    std::optional<GbPlatform> overridePlatform;
    if (context.launchOverride) {
        overridePlatform = launchPlatformFromString(*context.launchOverride);
    }
    return selectLaunchPlatform(header, dmgOnly, dualMode, overridePlatform);
}

LoadedSession loadSession(SessionLoadRequest request,
    const SessionLoadContext& context,
    std::shared_ptr<GbSerialLink> serialLink,
    std::shared_ptr<GbInfraredLink> infraredLink)
{
    if (!request.display) {
        throw std::runtime_error("No display attached");
    }

    const GbCartridgeHeader header = request.fromMemory
        ? GbCartridge::readHeader(request.romData)
        : GbCartridge::readHeader(request.romPath);
    const bool cartridgeInfrared = header.type == 0xFE || header.type == 0xFF;
    GbPlatform targetPlatform = selectedPlatform(header, context);
    if (infraredLink && !cartridgeInfrared) {
        // Console IR (FF56) only exists on the CGB platform; HuC1/HuC3
        // cartridge IR works on whichever platform the game normally uses.
        targetPlatform = GbPlatform::gbc;
    }

    auto session = std::make_unique<Gb>(targetPlatform, request.display,
        std::move(request.sound), request.input, std::move(serialLink),
        std::move(infraredLink));
    session->setSaveDirectory(request.saveDirectory);
    session->setSoundEnabled(request.soundEnabled);
    if (request.fromMemory) {
        session->loadCartridge(request.romData, request.saveIdentity);
    } else {
        session->loadCartridge(request.romPath.c_str());
    }

    LoadedSession loaded;
    loaded.session = std::move(session);
    loaded.fixedLaunchPlatform = header.cgbOnly;
    loaded.cameraActive = header.type == 0xFC;
    loaded.infraredCapable = header.cgb || cartridgeInfrared;
    return loaded;
}

}  // namespace

std::vector<std::string> GbSessionHost::romExtensions() const
{
    return {"gb", "gbc", "sgb"};
}

std::optional<std::string> GbSessionHost::normalizeLaunchOverride(
    std::string_view value) const
{
    if (!launchPlatformFromString(value)) {
        return std::nullopt;
    }
    return std::string(value);
}

std::vector<std::string> GbSessionHost::launchPreferenceKeys() const
{
    return {"dmgOnly", "dualMode"};
}

LoadedSession GbSessionHost::load(SessionLoadRequest request,
    const SessionLoadContext& context) const
{
    return loadSession(std::move(request), context, nullptr, nullptr);
}

std::vector<LoadedSession> GbSessionHost::loadLink(SessionLinkRequest request) const
{
    if (request.players.size() < 2) {
        throw std::runtime_error("Link Play needs at least two players");
    }

    std::vector<LoadedSession> sessions;
    if (request.infrared) {
        if (request.players.size() != 2) {
            throw std::runtime_error("Infrared link needs two players");
        }
        const auto [firstIr, secondIr] = createLocalInfraredLinkPair();
        sessions.push_back(loadSession(std::move(request.players.at(0)),
            request.context, nullptr, firstIr));
        sessions.push_back(loadSession(std::move(request.players.at(1)),
            request.context, nullptr, secondIr));
        for (const LoadedSession& loaded : sessions) {
            if (!loaded.infraredCapable) {
                throw std::runtime_error(
                    "Infrared link requires CGB-capable or HuC1/HuC3 games");
            }
        }
        return sessions;
    }

    std::vector<std::shared_ptr<GbSerialLink>> endpoints;
    if (request.players.size() == 2) {
        const auto pair = createLocalSerialLinkPair();
        endpoints = {pair.first, pair.second};
    } else {
        endpoints = createFourPlayerAdapter(
            static_cast<int>(request.players.size()));
    }
    for (std::size_t player = 0; player < request.players.size(); ++player) {
        sessions.push_back(loadSession(std::move(request.players[player]),
            request.context, std::move(endpoints[player]), nullptr));
    }
    return sessions;
}

std::unique_ptr<SessionHost> createGbSessionHost()
{
    return std::make_unique<GbSessionHost>();
}

}  // namespace qnemu
