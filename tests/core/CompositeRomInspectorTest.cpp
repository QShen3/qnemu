/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "qnemu/core/CompositeRomInspector.h"

namespace qnemuTest
{

namespace
{

/// Inspector with a one-byte format signature.  A lenient inspector has no
/// signature and accepts any non-empty buffer, like the Game Boy header reader.
class FakeInspector final : public qnemu::RomInspector
{
public:
    FakeInspector(std::vector<std::string> extensions, qnemu::PlatformId platform,
        uint8_t magic, std::string title, bool strict) :
        extensions_(std::move(extensions)),
        platform_(platform),
        magic_(magic),
        title_(std::move(title)),
        strict_(strict)
    {
    }

    std::vector<std::string> extensions() const override { return extensions_; }

    bool supportsExtension(std::string_view extension) const override
    {
        for (const std::string& supported : extensions_) {
            if (supported == extension) {
                return true;
            }
        }
        return false;
    }

    qnemu::PlatformId platformForExtension(std::string_view /*extension*/) const override
    {
        return platform_;
    }

    bool matchesBuffer(const std::vector<uint8_t>& data) const override
    {
        return strict_ && hasSignature(data);
    }

    qnemu::RomProbeResult inspectFile(const std::string& path) const override
    {
        qnemu::RomProbeResult result;
        result.valid = true;
        result.metadata.platform = platform_;
        result.metadata.title = title_ + ":" + path;
        return result;
    }

    qnemu::RomProbeResult inspectBuffer(const std::vector<uint8_t>& data) const override
    {
        qnemu::RomProbeResult result;
        if (!strict_ ? !data.empty() : hasSignature(data)) {
            result.valid = true;
            result.metadata.platform = platform_;
            result.metadata.title = title_ + ":buffer";
            return result;
        }
        result.error = title_ + " rejected the buffer";
        return result;
    }

private:
    bool hasSignature(const std::vector<uint8_t>& data) const
    {
        return !data.empty() && data.front() == magic_;
    }

    std::vector<std::string> extensions_;
    qnemu::PlatformId platform_;
    uint8_t magic_;
    std::string title_;
    bool strict_;
};

std::unique_ptr<qnemu::CompositeRomInspector> makeComposite(bool strictGb = true)
{
    auto composite = std::make_unique<qnemu::CompositeRomInspector>();
    composite->add(std::make_unique<FakeInspector>(std::vector<std::string> {"gb", "gbc"},
        qnemu::PlatformId::gameBoy, 0xAA, "gb", strictGb));
    composite->add(std::make_unique<FakeInspector>(std::vector<std::string> {"nes"},
        qnemu::PlatformId::familyComputer, 0x4E, "fc", true));
    return composite;
}

}  // namespace

TEST(CompositeRomInspectorTest, UnionsExtensionsAndRoutesFilesByExtension)
{
    const auto composite = makeComposite();

    EXPECT_EQ(composite->extensions(), (std::vector<std::string> {"gb", "gbc", "nes"}));
    EXPECT_TRUE(composite->supportsExtension("nes"));
    EXPECT_FALSE(composite->supportsExtension("bin"));
    EXPECT_EQ(composite->platformForExtension("nes"), qnemu::PlatformId::familyComputer);
    EXPECT_EQ(composite->platformForExtension("gbc"), qnemu::PlatformId::gameBoy);

    EXPECT_EQ(composite->inspectFile("C:/roms/game.NES").metadata.title, "fc:C:/roms/game.NES");
    EXPECT_EQ(composite->inspectFile("C:/roms/game.gb").metadata.title, "gb:C:/roms/game.gb");
    // A dot in a directory name is not an extension.
    EXPECT_FALSE(composite->inspectFile("C:/roms.v1/game").valid);
}

TEST(CompositeRomInspectorTest, RejectsUnsupportedExtensions)
{
    const auto composite = makeComposite();

    const qnemu::RomProbeResult probe = composite->inspectFile("game.bin");
    EXPECT_FALSE(probe.valid);
    EXPECT_NE(probe.error.find("Unsupported ROM type: bin"), std::string::npos) << probe.error;
}

TEST(CompositeRomInspectorTest, RoutesNamelessBuffersBySignature)
{
    const auto composite = makeComposite();

    // The FC signature wins even though the GB inspector is registered first.
    EXPECT_EQ(composite->inspectBuffer({0x4E, 0x45}).metadata.title, "fc:buffer");
    EXPECT_EQ(composite->inspectBuffer({0xAA, 0x00}).metadata.title, "gb:buffer");
    EXPECT_TRUE(composite->matchesBuffer({0x4E}));
    EXPECT_FALSE(composite->matchesBuffer({0x00}));
}

TEST(CompositeRomInspectorTest, FallsBackToTheFirstValidProbe)
{
    const auto composite = makeComposite(false);

    EXPECT_EQ(composite->inspectBuffer({0x01}).metadata.title, "gb:buffer");
    EXPECT_FALSE(composite->matchesBuffer({0x01}));

    const qnemu::RomProbeResult empty = composite->inspectBuffer({});
    EXPECT_FALSE(empty.valid);
    EXPECT_FALSE(empty.error.empty());
}

TEST(CompositeRomInspectorTest, RoutesNamedBuffersByExtension)
{
    const auto composite = makeComposite(false);

    // The entry name decides: a GB-looking buffer named .nes is still handed
    // to the FC inspector, which rejects it.
    EXPECT_FALSE(composite->inspectNamedBuffer("game.nes", {0xAA}).valid);
    EXPECT_EQ(composite->inspectNamedBuffer("game.gb", {0x4E}).metadata.title, "gb:buffer");
    // Without an extension the signature takes over.
    EXPECT_EQ(composite->inspectNamedBuffer("game", {0x4E}).metadata.title, "fc:buffer");
}

TEST(CompositeRomInspectorTest, PlatformForUnknownExtensionUsesTheFirstInspector)
{
    const auto composite = makeComposite();
    EXPECT_EQ(composite->platformForExtension("bin"), qnemu::PlatformId::gameBoy);

    const qnemu::CompositeRomInspector empty;
    EXPECT_EQ(empty.platformForExtension("bin"), qnemu::PlatformId::gameBoy);
    EXPECT_FALSE(empty.supportsExtension("gb"));
    EXPECT_TRUE(empty.extensions().empty());
    EXPECT_FALSE(empty.inspectBuffer({0x01}).valid);
}

TEST(CompositeRomInspectorTest, RomExtensionOfReadsTheLastPathComponent)
{
    EXPECT_EQ(qnemu::romExtensionOf("game.NES"), "nes");
    EXPECT_EQ(qnemu::romExtensionOf("C:\\roms\\game.gb"), "gb");
    EXPECT_EQ(qnemu::romExtensionOf("C:/roms.v1/game"), "");
    EXPECT_EQ(qnemu::romExtensionOf("game."), "");
    EXPECT_EQ(qnemu::romExtensionOf("game"), "");
}

}  // namespace qnemuTest
