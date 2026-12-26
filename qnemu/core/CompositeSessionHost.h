/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "qnemu/core/SessionHost.h"

namespace qnemu
{

/**
 * Routes session loading to the console host that claims the ROM's extension.
 *
 * AppController only ever holds one SessionHost; every console registers its
 * own implementation here.  A selected host receives only the launch override
 * and preference keys it defines itself, so tokens that belong to another
 * console are ignored instead of leaking into it.
 */
class CompositeSessionHost final : public SessionHost
{
public:
    CompositeSessionHost() = default;
    explicit CompositeSessionHost(std::vector<std::unique_ptr<SessionHost>> hosts);

    void add(std::unique_ptr<SessionHost> host);

    /// The host that claims `extension` (case-insensitive), or nullptr.
    const SessionHost* hostForExtension(std::string_view extension) const;

    std::vector<std::string> romExtensions() const override;
    std::optional<std::string> normalizeLaunchOverride(
        std::string_view value) const override;
    std::vector<std::string> launchPreferenceKeys() const override;
    bool supportsLinkPlay() const override;
    LoadedSession load(SessionLoadRequest request,
        const SessionLoadContext& context) const override;
    std::vector<LoadedSession> loadLink(SessionLinkRequest request) const override;

private:
    const SessionHost* hostForRequest(const SessionLoadRequest& request) const;
    static SessionLoadContext contextFor(const SessionHost& host,
        const SessionLoadContext& context);

    std::vector<std::unique_ptr<SessionHost>> hosts_;
};

}  // namespace qnemu
