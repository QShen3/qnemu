/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "qnemu/gb/GbSessionHost.h"
#include "tests/support/MemoryDisplay.h"
#include "tests/support/NullSound.h"

namespace qnemuTest
{

namespace
{

std::vector<uint8_t> makeRom(const char* title, uint8_t cgbFlag)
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

qnemu::SessionLoadRequest makeRequest(const std::string& name,
    std::vector<uint8_t> data, std::shared_ptr<qnemu::DisplayInterface> display,
    std::shared_ptr<qnemu::InputInterface> input)
{
    qnemu::SessionLoadRequest request;
    request.romPath = name;
    request.saveIdentity = name;
    request.displayName = name;
    request.fromMemory = true;
    request.romData = std::move(data);
    request.saveDirectory = "qnemu-session-host-test-saves";
    request.display = std::move(display);
    request.input = std::move(input);
    request.sound = std::make_unique<NullSound>();
    return request;
}

}  // namespace

TEST(GbSessionHostTest, NormalizesLaunchOverridesAndPreferences)
{
    const qnemu::GbSessionHost host;
    EXPECT_EQ(host.normalizeLaunchOverride("gb"), std::string("gb"));
    EXPECT_EQ(host.normalizeLaunchOverride("sgb"), std::string("sgb"));
    EXPECT_EQ(host.normalizeLaunchOverride("gbc"), std::string("gbc"));
    EXPECT_FALSE(host.normalizeLaunchOverride("dmg").has_value());
    EXPECT_EQ(host.launchPreferenceKeys(),
        std::vector<std::string>({"dmgOnly", "dualMode"}));
    EXPECT_EQ(host.romExtensions(),
        std::vector<std::string>({"gb", "gbc", "sgb"}));
}

TEST(GbSessionHostTest, LoadsSessionAndReportsCapabilities)
{
    const qnemu::GbSessionHost host;
    auto display = std::make_shared<MemoryDisplay>();
    std::shared_ptr<qnemu::InputInterface> input;
    auto request = makeRequest("cgb", makeRom("CGB!", 0xC0), display, input);
    qnemu::LoadedSession loaded = host.load(std::move(request), {});
    ASSERT_NE(loaded.session, nullptr);
    EXPECT_TRUE(loaded.fixedLaunchPlatform);
    EXPECT_FALSE(loaded.cameraActive);
    EXPECT_TRUE(loaded.infraredCapable);
    EXPECT_EQ(loaded.session->frameSize(), std::make_pair(160, 144));
    loaded.session->setPaused(true);
    EXPECT_TRUE(loaded.session->isPaused());
    loaded.session->stop();
}

TEST(GbSessionHostTest, LoadLinkWiresSerialAndValidatesInfrared)
{
    const qnemu::GbSessionHost host;
    std::vector<qnemu::SessionLoadRequest> players;
    for (int player = 0; player < 2; ++player) {
        players.push_back(makeRequest("dmg" + std::to_string(player),
            makeRom("DMG!", 0x00), std::make_shared<MemoryDisplay>(), {}));
    }
    qnemu::SessionLinkRequest serial;
    serial.players = std::move(players);
    serial.infrared = false;
    std::vector<qnemu::LoadedSession> sessions = host.loadLink(std::move(serial));
    ASSERT_EQ(sessions.size(), 2U);
    EXPECT_NE(sessions.at(0).session, nullptr);
    EXPECT_NE(sessions.at(1).session, nullptr);
    for (auto& loaded : sessions) {
        loaded.session->stop();
    }

    std::vector<qnemu::SessionLoadRequest> irPlayers;
    for (int player = 0; player < 2; ++player) {
        irPlayers.push_back(makeRequest("dmg" + std::to_string(player),
            makeRom("DMG!", 0x00), std::make_shared<MemoryDisplay>(), {}));
    }
    qnemu::SessionLinkRequest infrared;
    infrared.players = std::move(irPlayers);
    infrared.infrared = true;
    EXPECT_THROW(host.loadLink(std::move(infrared)), std::runtime_error);
}

}  // namespace qnemuTest
