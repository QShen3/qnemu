/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <memory>

#include "qnemu/core/SessionHost.h"

namespace qnemu
{

/// FC (NES) implementation of SessionHost.
class FcSessionHost final : public SessionHost
{
public:
    std::vector<std::string> romExtensions() const override;
    std::optional<std::string> normalizeLaunchOverride(
        std::string_view value) const override;
    std::vector<std::string> launchPreferenceKeys() const override;
    bool supportsLinkPlay() const override { return false; }
    LoadedSession load(SessionLoadRequest request,
        const SessionLoadContext& context) const override;
    std::vector<LoadedSession> loadLink(SessionLinkRequest request) const override;
};

std::unique_ptr<SessionHost> createFcSessionHost();

}  // namespace qnemu
