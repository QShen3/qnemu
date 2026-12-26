/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/core/CompositeSessionHost.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <utility>

#include "qnemu/core/CompositeRomInspector.h"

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

std::runtime_error unsupportedRom(const SessionLoadRequest& request)
{
    const std::string extension = request.romExtension.empty()
        ? romExtensionOf(request.romPath)
        : request.romExtension;
    return std::runtime_error("Unsupported ROM type: "
        + (extension.empty() ? std::string("(unknown)") : extension));
}

void appendUnique(std::vector<std::string>& target, const std::vector<std::string>& values)
{
    for (const std::string& value : values) {
        if (std::find(target.begin(), target.end(), value) == target.end()) {
            target.push_back(value);
        }
    }
}

}  // namespace

CompositeSessionHost::CompositeSessionHost(
    std::vector<std::unique_ptr<SessionHost>> hosts) :
    hosts_(std::move(hosts))
{
}

void CompositeSessionHost::add(std::unique_ptr<SessionHost> host)
{
    if (host) {
        hosts_.push_back(std::move(host));
    }
}

const SessionHost* CompositeSessionHost::hostForExtension(
    std::string_view extension) const
{
    const std::string lower = lowercase(extension);
    if (lower.empty()) {
        return nullptr;
    }
    for (const auto& host : hosts_) {
        for (const std::string& supported : host->romExtensions()) {
            if (lowercase(supported) == lower) {
                return host.get();
            }
        }
    }
    return nullptr;
}

const SessionHost* CompositeSessionHost::hostForRequest(
    const SessionLoadRequest& request) const
{
    // Archive entries carry their own extension; plain files use the path.
    const std::string extension = request.romExtension.empty()
        ? romExtensionOf(request.romPath)
        : request.romExtension;
    return hostForExtension(extension);
}

SessionLoadContext CompositeSessionHost::contextFor(const SessionHost& host,
    const SessionLoadContext& context)
{
    SessionLoadContext filtered;
    if (context.launchOverride) {
        filtered.launchOverride = host.normalizeLaunchOverride(*context.launchOverride);
    }
    for (const std::string& key : host.launchPreferenceKeys()) {
        const auto it = context.preferences.find(key);
        if (it != context.preferences.end()) {
            filtered.preferences.emplace(key, it->second);
        }
    }
    return filtered;
}

std::vector<std::string> CompositeSessionHost::romExtensions() const
{
    std::vector<std::string> extensions;
    for (const auto& host : hosts_) {
        appendUnique(extensions, host->romExtensions());
    }
    return extensions;
}

std::optional<std::string> CompositeSessionHost::normalizeLaunchOverride(
    std::string_view value) const
{
    for (const auto& host : hosts_) {
        std::optional<std::string> normalized = host->normalizeLaunchOverride(value);
        if (normalized) {
            return normalized;
        }
    }
    return std::nullopt;
}

std::vector<std::string> CompositeSessionHost::launchPreferenceKeys() const
{
    std::vector<std::string> keys;
    for (const auto& host : hosts_) {
        appendUnique(keys, host->launchPreferenceKeys());
    }
    return keys;
}

bool CompositeSessionHost::supportsLinkPlay() const
{
    return std::any_of(hosts_.begin(), hosts_.end(),
        [](const std::unique_ptr<SessionHost>& host) {
            return host->supportsLinkPlay();
        });
}

LoadedSession CompositeSessionHost::load(SessionLoadRequest request,
    const SessionLoadContext& context) const
{
    const SessionHost* host = hostForRequest(request);
    if (host == nullptr) {
        throw unsupportedRom(request);
    }
    return host->load(std::move(request), contextFor(*host, context));
}

std::vector<LoadedSession> CompositeSessionHost::loadLink(
    SessionLinkRequest request) const
{
    if (request.players.size() < 2) {
        throw std::runtime_error("Link Play needs at least two players");
    }

    const SessionHost* host = hostForRequest(request.players.front());
    if (host == nullptr) {
        throw unsupportedRom(request.players.front());
    }
    for (const SessionLoadRequest& player : request.players) {
        if (hostForRequest(player) != host) {
            throw std::runtime_error("Link Play needs games from the same console");
        }
    }
    if (!host->supportsLinkPlay()) {
        throw std::runtime_error("Link Play is not supported for this console");
    }

    request.context = contextFor(*host, request.context);
    return host->loadLink(std::move(request));
}

}  // namespace qnemu
