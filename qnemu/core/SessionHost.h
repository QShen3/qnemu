/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "qnemu/core/EmulatorSession.h"
// SessionLoadRequest owns a sound sink, so its destructor needs the complete
// type in every translation unit that includes this header.
#include "qnemu/sound/SoundInterface.h"

namespace qnemu
{

class DisplayInterface;
class InputInterface;
class SoundInterface;

/// One player/ROM load request handed to a console-specific SessionHost.
struct SessionLoadRequest
{
    std::string romPath;
    /// Lowercase ROM extension without the dot ("nes").  Set for archive
    /// entries, whose `romPath` is the archive itself; empty when unknown.
    std::string romExtension;
    std::string saveIdentity;
    bool fromMemory = false;
    std::vector<uint8_t> romData;
    std::string saveDirectory;
    std::string displayName;
    std::shared_ptr<DisplayInterface> display;
    std::shared_ptr<InputInterface> input;
    std::unique_ptr<SoundInterface> sound;
    bool soundEnabled = true;
};

/// User/host launch choices.  `preferences` keys are defined by the host
/// (the GB host reads "dmgOnly" and "dualMode").
struct SessionLoadContext
{
    std::optional<std::string> launchOverride;
    std::map<std::string, std::string> preferences;
};

/// One loaded session plus the host-facing capability flags the UI needs.
struct LoadedSession
{
    std::unique_ptr<EmulatorSession> session;
    bool fixedLaunchPlatform = false;
    bool cameraActive = false;
    bool infraredCapable = false;
};

struct SessionLinkRequest
{
    std::vector<SessionLoadRequest> players;
    bool infrared = false;
    SessionLoadContext context;
};

/**
 * Console-family factory/loader used by AppController.
 *
 * The GB implementation lives in qnemu/gb/GbSessionHost and owns cartridge
 * header parsing, launch platform policy, link-cable endpoints, infrared
 * pairing and peripheral flags.  Future consoles implement this same
 * interface (possibly one host per platform family).
 */
class SessionHost
{
public:
    virtual ~SessionHost() = default;

    /// Lowercase ROM suffixes accepted by this host (without dot).
    virtual std::vector<std::string> romExtensions() const = 0;

    /// Returns the canonical launch-override token, or nullopt if unsupported.
    virtual std::optional<std::string> normalizeLaunchOverride(
        std::string_view value) const = 0;

    /// Host-defined preference keys exposed to the Settings/AppSettings layer.
    virtual std::vector<std::string> launchPreferenceKeys() const = 0;

    /// True when this host can wire two or more systems together.  A routing
    /// host uses it to reject link play before any session is created.
    virtual bool supportsLinkPlay() const { return true; }

    virtual LoadedSession load(SessionLoadRequest request,
        const SessionLoadContext& context) const = 0;

    /// Loads two or more systems wired together (serial link or infrared).
    virtual std::vector<LoadedSession> loadLink(SessionLinkRequest request) const = 0;
};

}  // namespace qnemu
