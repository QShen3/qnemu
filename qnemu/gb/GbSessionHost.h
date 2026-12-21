/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <memory>

#include "qnemu/core/SessionHost.h"

namespace qnemu
{

/// Game Boy / Game Boy Color implementation of SessionHost.
class GbSessionHost final : public SessionHost
{
public:
    std::vector<std::string> romExtensions() const override;
    std::optional<std::string> normalizeLaunchOverride(
        std::string_view value) const override;
    std::vector<std::string> launchPreferenceKeys() const override;
    LoadedSession load(SessionLoadRequest request,
        const SessionLoadContext& context) const override;
    std::vector<LoadedSession> loadLink(SessionLinkRequest request) const override;
};

std::unique_ptr<SessionHost> createGbSessionHost();

}  // namespace qnemu
