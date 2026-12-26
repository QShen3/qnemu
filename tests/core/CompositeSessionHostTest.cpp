/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "qnemu/core/CompositeSessionHost.h"
#include "qnemu/gb/GbSessionHost.h"
#include "tests/support/MemoryDisplay.h"
#include "tests/support/NullSound.h"

namespace qnemuTest
{

namespace
{

class FakeHost final : public qnemu::SessionHost
{
public:
    FakeHost(std::vector<std::string> extensions, std::vector<std::string> overrides,
        std::vector<std::string> preferenceKeys, bool linkPlay) :
        extensions_(std::move(extensions)),
        overrides_(std::move(overrides)),
        preferenceKeys_(std::move(preferenceKeys)),
        linkPlay_(linkPlay)
    {
    }

    std::vector<std::string> romExtensions() const override { return extensions_; }

    std::optional<std::string> normalizeLaunchOverride(
        std::string_view value) const override
    {
        for (const std::string& supported : overrides_) {
            if (supported == value) {
                return std::string(value);
            }
        }
        return std::nullopt;
    }

    std::vector<std::string> launchPreferenceKeys() const override { return preferenceKeys_; }

    bool supportsLinkPlay() const override { return linkPlay_; }

    qnemu::LoadedSession load(qnemu::SessionLoadRequest request,
        const qnemu::SessionLoadContext& context) const override
    {
        ++loadCount;
        lastRomPath = request.romPath;
        lastContext = context;
        return {};
    }

    std::vector<qnemu::LoadedSession> loadLink(qnemu::SessionLinkRequest request) const override
    {
        ++linkCount;
        lastLinkContext = request.context;
        return std::vector<qnemu::LoadedSession>(request.players.size());
    }

    mutable int loadCount = 0;
    mutable int linkCount = 0;
    mutable std::string lastRomPath;
    mutable qnemu::SessionLoadContext lastContext;
    mutable qnemu::SessionLoadContext lastLinkContext;

private:
    std::vector<std::string> extensions_;
    std::vector<std::string> overrides_;
    std::vector<std::string> preferenceKeys_;
    bool linkPlay_;
};

struct FakeHosts
{
    FakeHosts() : composite(std::make_unique<qnemu::CompositeSessionHost>())
    {
        auto gbHost = std::make_unique<FakeHost>(std::vector<std::string> {"gb", "gbc"},
            std::vector<std::string> {"gb", "sgb", "gbc"},
            std::vector<std::string> {"dmgOnly", "dualMode"}, true);
        gb = gbHost.get();
        composite->add(std::move(gbHost));

        auto fcHost = std::make_unique<FakeHost>(std::vector<std::string> {"nes"},
            std::vector<std::string> {"fc", "ntsc", "pal"},
            std::vector<std::string> {"fcRegion"}, false);
        fc = fcHost.get();
        composite->add(std::move(fcHost));
    }

    std::unique_ptr<qnemu::CompositeSessionHost> composite;
    FakeHost* gb = nullptr;
    FakeHost* fc = nullptr;
};

qnemu::SessionLoadRequest makeRequest(std::string romPath, std::string romExtension = {})
{
    qnemu::SessionLoadRequest request;
    request.romPath = std::move(romPath);
    request.romExtension = std::move(romExtension);
    request.saveIdentity = request.romPath;
    request.displayName = request.romPath;
    return request;
}

std::vector<uint8_t> makeGbRom(const char* title, uint8_t cgbFlag)
{
    const std::array<uint8_t, 48> logo = {
        0xCE, 0xED, 0x66, 0x66, 0xCC, 0x0D, 0x00, 0x0B,
        0x03, 0x73, 0x00, 0x83, 0x00, 0x0C, 0x00, 0x0D,
        0x00, 0x08, 0x11, 0x1F, 0x88, 0x89, 0x00, 0x0E,
        0xDC, 0xCC, 0x6E, 0xE6, 0xDD, 0xDD, 0xD9, 0x99,
        0xBB, 0xBB, 0x67, 0x63, 0x6E, 0x0E, 0xEC, 0xCC,
        0xDD, 0xDC, 0x99, 0x9F, 0xBB, 0xB9, 0x33, 0x3E,
    };
    std::vector<uint8_t> data(0x8000, 0);
    std::copy(logo.begin(), logo.end(), data.begin() + 0x104);
    for (std::size_t index = 0; title[index] != '\0' && 0x134 + index < 0x143; ++index) {
        data.at(0x134 + index) = static_cast<uint8_t>(title[index]);
    }
    data.at(0x143) = cgbFlag;
    data.at(0x147) = 0x00;
    data.at(0x148) = 0x00;
    data.at(0x149) = 0x00;
    data.at(0x14A) = 0x01;
    data.at(0x14B) = 0x33;
    uint8_t checksum = 0;
    for (std::size_t address = 0x134; address <= 0x14C; ++address) {
        checksum = static_cast<uint8_t>(checksum - data.at(address) - 1);
    }
    data.at(0x14D) = checksum;
    if (cgbFlag == 0xC0) {
        uint16_t global = 0;
        for (std::size_t address = 0; address < data.size(); ++address) {
            if (address != 0x14E && address != 0x14F) {
                global = static_cast<uint16_t>(
                    global + static_cast<uint8_t>(data.at(address)));
            }
        }
        data.at(0x14E) = static_cast<uint8_t>(global >> 8);
        data.at(0x14F) = static_cast<uint8_t>(global & 0xFF);
    }
    return data;
}

}  // namespace

TEST(CompositeSessionHostTest, RoutesLoadByRomPathExtension)
{
    FakeHosts hosts;

    hosts.composite->load(makeRequest("C:/roms/game.gbc"), {});
    EXPECT_EQ(hosts.gb->loadCount, 1);
    EXPECT_EQ(hosts.gb->lastRomPath, "C:/roms/game.gbc");
    EXPECT_EQ(hosts.fc->loadCount, 0);

    hosts.composite->load(makeRequest("C:/roms/game.nes"), {});
    EXPECT_EQ(hosts.fc->loadCount, 1);
    EXPECT_EQ(hosts.gb->loadCount, 1);
}

TEST(CompositeSessionHostTest, RoutesArchiveEntriesByRomExtension)
{
    FakeHosts hosts;

    // The archive path says nothing about the console; the entry name does.
    hosts.composite->load(makeRequest("C:/roms/game.zip", "nes"), {});
    EXPECT_EQ(hosts.fc->loadCount, 1);
    EXPECT_EQ(hosts.gb->loadCount, 0);

    // Extension matching is case-insensitive.
    hosts.composite->load(makeRequest("C:/roms/game.zip", "NES"), {});
    EXPECT_EQ(hosts.fc->loadCount, 2);
    EXPECT_EQ(hosts.gb->loadCount, 0);
    EXPECT_NE(hosts.composite->hostForExtension("NES"), nullptr);
}

TEST(CompositeSessionHostTest, ThrowsForUnsupportedRom)
{
    FakeHosts hosts;

    try {
        hosts.composite->load(makeRequest("C:/roms/game.bin"), {});
        FAIL() << "expected an exception";
    } catch (const std::runtime_error& error) {
        EXPECT_NE(std::string(error.what()).find("Unsupported ROM type: bin"),
            std::string::npos) << error.what();
    }

    EXPECT_THROW(hosts.composite->load(makeRequest("C:/roms/game"), {}), std::runtime_error);
    EXPECT_EQ(hosts.gb->loadCount, 0);
    EXPECT_EQ(hosts.fc->loadCount, 0);
}

TEST(CompositeSessionHostTest, PassesOnlyTheHostsOwnContext)
{
    FakeHosts hosts;

    qnemu::SessionLoadContext context;
    context.launchOverride = "ntsc";
    context.preferences.emplace("dmgOnly", "gb");
    context.preferences.emplace("dualMode", "gbc");
    context.preferences.emplace("fcRegion", "pal");

    hosts.composite->load(makeRequest("game.nes"), context);
    const qnemu::SessionLoadContext& fcContext = hosts.fc->lastContext;
    EXPECT_EQ(fcContext.launchOverride, std::optional<std::string>("ntsc"));
    EXPECT_EQ(fcContext.preferences.size(), 1U);
    EXPECT_EQ(fcContext.preferences.at("fcRegion"), "pal");

    hosts.composite->load(makeRequest("game.gb"), context);
    const qnemu::SessionLoadContext& gbContext = hosts.gb->lastContext;
    EXPECT_FALSE(gbContext.launchOverride.has_value());
    EXPECT_EQ(gbContext.preferences.size(), 2U);
    EXPECT_EQ(gbContext.preferences.at("dmgOnly"), "gb");
    EXPECT_EQ(gbContext.preferences.count("fcRegion"), 0U);
}

TEST(CompositeSessionHostTest, UnionsExtensionsOverridesAndPreferenceKeys)
{
    FakeHosts hosts;

    EXPECT_EQ(hosts.composite->romExtensions(),
        (std::vector<std::string> {"gb", "gbc", "nes"}));
    EXPECT_EQ(hosts.composite->launchPreferenceKeys(),
        (std::vector<std::string> {"dmgOnly", "dualMode", "fcRegion"}));
    EXPECT_EQ(hosts.composite->normalizeLaunchOverride("gbc"), std::string("gbc"));
    EXPECT_EQ(hosts.composite->normalizeLaunchOverride("pal"), std::string("pal"));
    EXPECT_FALSE(hosts.composite->normalizeLaunchOverride("dmg").has_value());
    EXPECT_TRUE(hosts.composite->supportsLinkPlay());

    const qnemu::CompositeSessionHost empty;
    EXPECT_TRUE(empty.romExtensions().empty());
    EXPECT_FALSE(empty.normalizeLaunchOverride("gb").has_value());
    EXPECT_FALSE(empty.supportsLinkPlay());
}

TEST(CompositeSessionHostTest, LinkPlayNeedsTwoPlayersFromOneConsole)
{
    FakeHosts hosts;

    qnemu::SessionLinkRequest mixed;
    mixed.players.push_back(makeRequest("first.gb"));
    mixed.players.push_back(makeRequest("second.nes"));
    EXPECT_THROW(hosts.composite->loadLink(std::move(mixed)), std::runtime_error);

    qnemu::SessionLinkRequest single;
    single.players.push_back(makeRequest("only.gb"));
    EXPECT_THROW(hosts.composite->loadLink(std::move(single)), std::runtime_error);

    qnemu::SessionLinkRequest unknown;
    unknown.players.push_back(makeRequest("first.bin"));
    unknown.players.push_back(makeRequest("second.bin"));
    EXPECT_THROW(hosts.composite->loadLink(std::move(unknown)), std::runtime_error);

    EXPECT_EQ(hosts.gb->linkCount, 0);
    EXPECT_EQ(hosts.fc->linkCount, 0);
}

TEST(CompositeSessionHostTest, LinkPlayIsRejectedWhenTheConsoleDoesNotSupportIt)
{
    FakeHosts hosts;

    qnemu::SessionLinkRequest request;
    request.players.push_back(makeRequest("first.nes"));
    request.players.push_back(makeRequest("second.nes"));
    EXPECT_THROW(hosts.composite->loadLink(std::move(request)), std::runtime_error);
    EXPECT_EQ(hosts.fc->linkCount, 0);
}

TEST(CompositeSessionHostTest, RoutesLinkPlayToTheSelectedHost)
{
    FakeHosts hosts;

    qnemu::SessionLinkRequest request;
    request.players.push_back(makeRequest("first.gb"));
    request.players.push_back(makeRequest("second.gbc"));
    request.context.launchOverride = "gbc";
    request.context.preferences.emplace("fcRegion", "pal");

    const std::vector<qnemu::LoadedSession> sessions =
        hosts.composite->loadLink(std::move(request));
    EXPECT_EQ(sessions.size(), 2U);
    EXPECT_EQ(hosts.gb->linkCount, 1);
    EXPECT_EQ(hosts.gb->lastLinkContext.launchOverride,
        std::optional<std::string>("gbc"));
    EXPECT_EQ(hosts.gb->lastLinkContext.preferences.count("fcRegion"), 0U);
    EXPECT_EQ(hosts.fc->linkCount, 0);
}

TEST(CompositeSessionHostTest, RoutesGameBoyRomsToTheGbHost)
{
    qnemu::CompositeSessionHost composite;
    composite.add(qnemu::createGbSessionHost());

    qnemu::SessionLoadRequest request = makeRequest("cgb.gbc");
    request.fromMemory = true;
    request.romData = makeGbRom("CGB!", 0xC0);
    request.saveDirectory = "qnemu-session-host-test-saves";
    request.display = std::make_shared<MemoryDisplay>();
    request.sound = std::make_unique<NullSound>();

    qnemu::LoadedSession loaded = composite.load(std::move(request), {});
    ASSERT_NE(loaded.session, nullptr);
    EXPECT_TRUE(loaded.fixedLaunchPlatform);
    EXPECT_EQ(loaded.session->frameSize(), std::make_pair(160, 144));
    loaded.session->stop();

    // FC images have no host yet, so the router reports the ROM type.
    EXPECT_THROW(composite.load(makeRequest("game.nes"), {}), std::runtime_error);
}

}  // namespace qnemuTest
