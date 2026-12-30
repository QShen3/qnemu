/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "qnemu/fc/Fc.h"
#include "qnemu/fc/FcSessionHost.h"
#include "tests/fc/FcTestUtils.h"

namespace qnemuTest
{

namespace
{

qnemu::SessionLoadRequest makeRequest(std::vector<uint8_t> image)
{
    qnemu::SessionLoadRequest request;
    request.display = std::make_shared<FakeDisplay>();
    request.fromMemory = true;
    request.romData = std::move(image);
    request.saveIdentity = "fc-session-test";
    return request;
}

}  // namespace

TEST(FcSessionHostTest, DescribesExtensionsOverridesAndCapabilities)
{
    qnemu::FcSessionHost host;
    EXPECT_EQ(host.romExtensions(), (std::vector<std::string> {"nes"}));
    EXPECT_EQ(host.normalizeLaunchOverride("fc"), std::optional<std::string>("fc"));
    EXPECT_EQ(host.normalizeLaunchOverride("NTSC"), std::optional<std::string>("ntsc"));
    EXPECT_EQ(host.normalizeLaunchOverride("pal"), std::optional<std::string>("pal"));
    EXPECT_FALSE(host.normalizeLaunchOverride("gb").has_value());
    EXPECT_FALSE(host.normalizeLaunchOverride("auto").has_value());
    EXPECT_FALSE(host.supportsLinkPlay());
    EXPECT_EQ(host.launchPreferenceKeys(), (std::vector<std::string> {"region"}));

    EXPECT_THROW(host.loadLink(qnemu::SessionLinkRequest {}), std::runtime_error);
}

TEST(FcSessionHostTest, LoadsSessionAndResolvesRegion)
{
    qnemu::FcSessionHost host;

    {
        auto request = makeRequest(makeNromImage(1, 0));
        qnemu::LoadedSession loaded = host.load(std::move(request), {});
        ASSERT_NE(loaded.session, nullptr);
        loaded.session->stop();
        auto* fc = dynamic_cast<qnemu::Fc*>(loaded.session.get());
        ASSERT_NE(fc, nullptr);
        EXPECT_EQ(fc->region(), qnemu::FcRegion::ntsc);
        EXPECT_EQ(fc->frameSize(), (std::pair<int, int> {256, 240}));
        EXPECT_FALSE(loaded.fixedLaunchPlatform);
        EXPECT_FALSE(loaded.cameraActive);
        EXPECT_FALSE(loaded.infraredCapable);
    }
    {
        std::vector<uint8_t> image = makeNromImage(1, 0);
        image[9] = 0x01;  // iNES TV system PAL
        qnemu::LoadedSession loaded = host.load(makeRequest(std::move(image)), {});
        loaded.session->stop();
        auto* fc = dynamic_cast<qnemu::Fc*>(loaded.session.get());
        ASSERT_NE(fc, nullptr);
        EXPECT_EQ(fc->region(), qnemu::FcRegion::pal);
    }
    {
        qnemu::SessionLoadContext context;
        context.preferences.emplace("region", "pal");
        qnemu::LoadedSession loaded = host.load(makeRequest(makeNromImage(1, 0)), context);
        loaded.session->stop();
        auto* fc = dynamic_cast<qnemu::Fc*>(loaded.session.get());
        ASSERT_NE(fc, nullptr);
        EXPECT_EQ(fc->region(), qnemu::FcRegion::pal);
    }
    {
        std::vector<uint8_t> image = makeNromImage(1, 0);
        image[9] = 0x01;
        qnemu::SessionLoadContext context;
        context.preferences.emplace("region", "pal");
        context.launchOverride = "ntsc";
        qnemu::LoadedSession loaded = host.load(makeRequest(std::move(image)), context);
        loaded.session->stop();
        auto* fc = dynamic_cast<qnemu::Fc*>(loaded.session.get());
        ASSERT_NE(fc, nullptr);
        EXPECT_EQ(fc->region(), qnemu::FcRegion::ntsc);
    }
    {
        std::vector<uint8_t> image = makeNromImage(1, 0);
        image[9] = 0x01;
        qnemu::SessionLoadContext context;
        context.launchOverride = "fc";
        qnemu::LoadedSession loaded = host.load(makeRequest(std::move(image)), context);
        loaded.session->stop();
        auto* fc = dynamic_cast<qnemu::Fc*>(loaded.session.get());
        ASSERT_NE(fc, nullptr);
        EXPECT_EQ(fc->region(), qnemu::FcRegion::pal);
    }
}

TEST(FcSessionHostTest, RejectsUnsupportedMapperAndLoadsFiles)
{
    qnemu::FcSessionHost host;
    EXPECT_THROW(host.load(makeRequest(makeNromImage(1, 0, 0x10)), {}),
        std::runtime_error);

    const std::filesystem::path path = std::filesystem::temp_directory_path()
        / "qnemu-fc-session-host-test.nes";
    {
        const std::vector<uint8_t> image = makeNromImage(1, 0);
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output.write(reinterpret_cast<const char*>(image.data()),
            static_cast<std::streamsize>(image.size()));
    }

    qnemu::SessionLoadRequest request;
    request.display = std::make_shared<FakeDisplay>();
    request.fromMemory = false;
    request.romPath = path.string();
    request.saveIdentity = "fc-file-test";
    std::error_code error;
    std::filesystem::remove(path, error);
    EXPECT_THROW(host.load(std::move(request), {}), std::runtime_error);

    {
        const std::vector<uint8_t> image = makeNromImage(1, 0);
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output.write(reinterpret_cast<const char*>(image.data()),
            static_cast<std::streamsize>(image.size()));
    }
    qnemu::SessionLoadRequest fileRequest;
    fileRequest.display = std::make_shared<FakeDisplay>();
    fileRequest.fromMemory = false;
    fileRequest.romPath = path.string();
    fileRequest.saveIdentity = "fc-file-test";
    qnemu::LoadedSession loaded = host.load(std::move(fileRequest), {});
    ASSERT_NE(loaded.session, nullptr);
    loaded.session->stop();
    auto* fc = dynamic_cast<qnemu::Fc*>(loaded.session.get());
    ASSERT_NE(fc, nullptr);
    EXPECT_EQ(fc->region(), qnemu::FcRegion::ntsc);
    std::filesystem::remove(path, error);
}

}  // namespace qnemuTest
