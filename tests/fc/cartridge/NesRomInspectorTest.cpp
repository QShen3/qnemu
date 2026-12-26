/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "qnemu/fc/cartridge/NesHeader.h"
#include "qnemu/fc/cartridge/NesRomInspector.h"

namespace qnemuTest
{

namespace
{

constexpr uint32_t PrgBank = 16 * 1024;
constexpr uint32_t ChrBank = 8 * 1024;

std::vector<uint8_t> makeImage(uint8_t prgBanks, uint8_t chrBanks, uint8_t flags6,
    uint8_t flags7)
{
    std::vector<uint8_t> data(qnemu::NesHeader::Size
            + static_cast<std::size_t>(prgBanks) * PrgBank
            + static_cast<std::size_t>(chrBanks) * ChrBank,
        0);
    data[0] = 0x4E;
    data[1] = 0x45;
    data[2] = 0x53;
    data[3] = 0x1A;
    data[4] = prgBanks;
    data[5] = chrBanks;
    data[6] = flags6;
    data[7] = flags7;
    return data;
}

std::filesystem::path writeTemporaryImage(const std::vector<uint8_t>& data,
    const std::string& name)
{
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / ("qnemu-" + name);
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(reinterpret_cast<const char*>(data.data()),
        static_cast<std::streamsize>(data.size()));
    return path;
}

}  // namespace

TEST(NesHeaderTest, ParsesInesHeader)
{
    // Mapper 19, vertical mirroring, battery (flags 6 = 0x33).
    const std::vector<uint8_t> image = makeImage(2, 1, 0x33, 0x10);
    const qnemu::NesHeader header = qnemu::parseNesHeader(image.data(), image.size());

    EXPECT_FALSE(header.nes2);
    EXPECT_EQ(header.mapper, 19);
    EXPECT_EQ(header.subMapper, 0);
    EXPECT_EQ(header.prgRomSize, 2U * PrgBank);
    EXPECT_EQ(header.chrRomSize, 1U * ChrBank);
    EXPECT_EQ(header.mirroring, qnemu::NesMirroring::vertical);
    EXPECT_TRUE(header.battery);
    EXPECT_FALSE(header.trainer);
    EXPECT_EQ(header.tvSystem, qnemu::NesTvSystem::ntsc);
    EXPECT_EQ(header.prgRomOffset, 16U);
    EXPECT_EQ(header.chrRomOffset, 16U + 2U * PrgBank);
    EXPECT_EQ(header.expectedSize, 16U + 2U * PrgBank + 1U * ChrBank);
    EXPECT_EQ(header.trailingBytes, 0U);
}

TEST(NesHeaderTest, ParsesTrainerAndFourScreenMirroring)
{
    std::vector<uint8_t> image = makeImage(1, 0, 0x0C, 0x00);
    image.resize(image.size() + qnemu::NesHeader::TrainerSize, 0xEE);
    const qnemu::NesHeader header = qnemu::parseNesHeader(image.data(), image.size());

    EXPECT_TRUE(header.trainer);
    EXPECT_EQ(header.mirroring, qnemu::NesMirroring::fourScreen);
    EXPECT_EQ(header.prgRomOffset, 16U + 512U);
    EXPECT_EQ(header.expectedSize, 16U + 512U + PrgBank);
}

TEST(NesHeaderTest, ParsesNes2Header)
{
    // Mapper 261 with submapper 1, 512 KiB PRG, CHR-RAM only, PAL.
    std::vector<uint8_t> image = makeImage(0x20, 0, 0x50, 0x08);
    image[8] = 0x11;
    image[9] = 0x00;
    image[10] = 0x07;
    image[11] = 0x07;
    image[12] = 0x01;
    image[15] = 0x01;
    const qnemu::NesHeader header = qnemu::parseNesHeader(image.data(), image.size());

    EXPECT_TRUE(header.nes2);
    EXPECT_EQ(header.mapper, 261);
    EXPECT_EQ(header.subMapper, 1);
    EXPECT_EQ(header.prgRomSize, 0x20U * PrgBank);
    EXPECT_EQ(header.chrRomSize, 0U);
    EXPECT_EQ(header.prgRamSize, 8192U);
    EXPECT_EQ(header.prgNvRamSize, 0U);
    EXPECT_EQ(header.chrRamSize, 8192U);
    EXPECT_EQ(header.tvSystem, qnemu::NesTvSystem::pal);
    EXPECT_EQ(header.defaultExpansionDevice, 1);
    EXPECT_FALSE(header.battery);
}

TEST(NesHeaderTest, Nes2BatteryRamImpliesBattery)
{
    std::vector<uint8_t> image = makeImage(1, 0, 0x00, 0x08);
    image[10] = 0x77;  // 8 KiB PRG-RAM plus 8 KiB battery-backed PRG-NVRAM
    const qnemu::NesHeader header = qnemu::parseNesHeader(image.data(), image.size());

    EXPECT_TRUE(header.battery);
    EXPECT_EQ(header.prgRamSize, 8192U);
    EXPECT_EQ(header.prgNvRamSize, 8192U);
}

TEST(NesHeaderTest, ParsesNes2HighNibbleRomSizes)
{
    // Byte 9 is CCCC PPPP: PRG and CHR both have a high nibble of 1, so the
    // sizes extend past the low-byte range.
    const uint64_t prgSize = 0x100ULL * PrgBank;
    const uint64_t chrSize = 0x100ULL * ChrBank;
    std::vector<uint8_t> image(
        static_cast<std::size_t>(qnemu::NesHeader::Size + prgSize + chrSize), 0);
    image[0] = 0x4E;
    image[1] = 0x45;
    image[2] = 0x53;
    image[3] = 0x1A;
    image[7] = 0x08;
    image[9] = 0x11;
    const qnemu::NesHeader header = qnemu::parseNesHeader(image.data(), image.size());

    EXPECT_TRUE(header.nes2);
    EXPECT_EQ(header.prgRomSize, prgSize);
    EXPECT_EQ(header.chrRomSize, chrSize);
    EXPECT_EQ(header.expectedSize, qnemu::NesHeader::Size + prgSize + chrSize);
    EXPECT_EQ(header.trailingBytes, 0U);
}

TEST(NesHeaderTest, ParsesNes2ExponentForm)
{
    // Both nibbles are $F: byte 4 is 0x06 (E = 1, MM = 2) -> 2 * 5 = 10 bytes
    // of PRG-ROM; byte 5 is 0x02 (E = 0, MM = 2) -> 1 * 5 = 5 bytes of CHR-ROM.
    std::vector<uint8_t> image(qnemu::NesHeader::Size + 10 + 5, 0);
    image[0] = 0x4E;
    image[1] = 0x45;
    image[2] = 0x53;
    image[3] = 0x1A;
    image[4] = 0x06;
    image[5] = 0x02;
    image[7] = 0x08;
    image[9] = 0xFF;
    const qnemu::NesHeader header = qnemu::parseNesHeader(image.data(), image.size());

    EXPECT_EQ(header.prgRomSize, 10U);
    EXPECT_EQ(header.chrRomSize, 5U);
    EXPECT_EQ(header.expectedSize, qnemu::NesHeader::Size + 10U + 5U);
    EXPECT_EQ(header.trailingBytes, 0U);
}

TEST(NesHeaderTest, ReadsInesTvSystemByte)
{
    std::vector<uint8_t> pal = makeImage(1, 0, 0x00, 0x00);
    pal[9] = 0x01;
    EXPECT_EQ(qnemu::parseNesHeader(pal.data(), pal.size()).tvSystem,
        qnemu::NesTvSystem::pal);

    // Reserved bits set: a dirty header whose TV system cannot be trusted.
    std::vector<uint8_t> dirty = makeImage(1, 0, 0x00, 0x00);
    dirty[9] = 0x03;
    EXPECT_EQ(qnemu::parseNesHeader(dirty.data(), dirty.size()).tvSystem,
        qnemu::NesTvSystem::unknown);
}

TEST(NesHeaderTest, ReadsInesPrgRamSizeAndIgnoresByteTen)
{
    std::vector<uint8_t> image = makeImage(1, 0, 0x00, 0x00);
    image[8] = 2;
    // iNES byte 10 holds unofficial TV-system / PRG-RAM presence flags, not
    // RAM sizes; it must not synthesize CHR-RAM or override byte 8.
    image[10] = 0x21;
    const qnemu::NesHeader header = qnemu::parseNesHeader(image.data(), image.size());

    EXPECT_EQ(header.prgRamSize, 16384U);
    EXPECT_EQ(header.chrRamSize, 0U);
}

TEST(NesHeaderTest, AcceptsTrailingData)
{
    std::vector<uint8_t> image = makeImage(1, 0, 0x00, 0x00);
    image.resize(image.size() + 512, 0x00);
    const qnemu::NesHeader header = qnemu::parseNesHeader(image.data(), image.size());

    EXPECT_EQ(header.expectedSize, 16U + PrgBank);
    EXPECT_EQ(header.trailingBytes, 512U);
}

TEST(NesHeaderTest, RejectsBadImages)
{
    const std::vector<uint8_t> tiny(10, 0);
    EXPECT_THROW(qnemu::parseNesHeader(tiny.data(), tiny.size()), std::runtime_error);

    std::vector<uint8_t> wrongMagic = makeImage(1, 0, 0x00, 0x00);
    wrongMagic[0] = 0x00;
    EXPECT_THROW(qnemu::parseNesHeader(wrongMagic.data(), wrongMagic.size()),
        std::runtime_error);

    const std::vector<uint8_t> noPrg = makeImage(0, 1, 0x00, 0x00);
    EXPECT_THROW(qnemu::parseNesHeader(noPrg.data(), noPrg.size()), std::runtime_error);

    std::vector<uint8_t> truncated = makeImage(2, 1, 0x00, 0x00);
    truncated.resize(truncated.size() - 1);
    EXPECT_THROW(qnemu::parseNesHeader(truncated.data(), truncated.size()),
        std::runtime_error);

    // Misc. ROMs follow CHR-ROM, but PRG/CHR still have to be complete.
    std::vector<uint8_t> miscTruncated = makeImage(1, 0, 0x00, 0x08);
    miscTruncated[14] = 1;
    miscTruncated.resize(miscTruncated.size() - 1);
    EXPECT_THROW(qnemu::parseNesHeader(miscTruncated.data(), miscTruncated.size()),
        std::runtime_error);

    // Exponent form with an absurd exponent must fail cleanly, not overflow.
    std::vector<uint8_t> hugeExponent = makeImage(1, 0, 0x00, 0x08);
    hugeExponent[4] = 0xFC;
    hugeExponent[9] = 0x0F;
    EXPECT_THROW(qnemu::parseNesHeader(hugeExponent.data(), hugeExponent.size()),
        std::runtime_error);

    EXPECT_FALSE(qnemu::hasNesMagic(tiny.data(), tiny.size()));
    EXPECT_FALSE(qnemu::hasNesMagic(nullptr, 0));
}

TEST(NesRomInspectorTest, ClassifiesInesImages)
{
    const qnemu::NesRomInspector inspector;
    EXPECT_EQ(inspector.extensions(), std::vector<std::string>({"nes"}));
    EXPECT_TRUE(inspector.supportsExtension("nes"));
    EXPECT_TRUE(inspector.supportsExtension("NES"));
    EXPECT_FALSE(inspector.supportsExtension("gb"));
    EXPECT_EQ(inspector.platformForExtension("nes"), qnemu::PlatformId::familyComputer);

    const std::vector<uint8_t> image = makeImage(1, 1, 0x21, 0x00);
    EXPECT_TRUE(inspector.matchesBuffer(image));
    EXPECT_FALSE(inspector.matchesBuffer({1, 2, 3}));

    const qnemu::RomProbeResult probe = inspector.inspectBuffer(image);
    ASSERT_TRUE(probe.valid) << probe.error;
    EXPECT_EQ(probe.metadata.platform, qnemu::PlatformId::familyComputer);
    // iNES headers carry no title or publisher; the library falls back to the
    // file name and the database.
    EXPECT_TRUE(probe.metadata.title.empty());
    EXPECT_EQ(probe.metadata.publisher, "Unknown");
    EXPECT_EQ(probe.metadata.region, "Unknown");
}

TEST(NesRomInspectorTest, RejectsInvalidBuffers)
{
    const qnemu::NesRomInspector inspector;

    const qnemu::RomProbeResult small = inspector.inspectBuffer({1, 2, 3});
    EXPECT_FALSE(small.valid);
    EXPECT_FALSE(small.error.empty());

    const std::vector<uint8_t> truncated = makeImage(2, 0, 0x00, 0x00);
    const qnemu::RomProbeResult cut =
        inspector.inspectBuffer(std::vector<uint8_t>(truncated.begin(), truncated.end() - 1));
    EXPECT_FALSE(cut.valid);
    EXPECT_NE(cut.error.find("truncated"), std::string::npos) << cut.error;
}

TEST(NesRomInspectorTest, ReadsHeadersFromFiles)
{
    const qnemu::NesRomInspector inspector;
    const std::vector<uint8_t> image = makeImage(1, 0, 0x21, 0x00);
    const std::filesystem::path path = writeTemporaryImage(image, "nes-inspector.nes");

    const qnemu::RomProbeResult probe = inspector.inspectFile(path.string());
    EXPECT_TRUE(probe.valid) << probe.error;
    EXPECT_EQ(probe.metadata.platform, qnemu::PlatformId::familyComputer);

    const std::filesystem::path cut =
        writeTemporaryImage(std::vector<uint8_t>(image.begin(), image.end() - 1),
            "nes-inspector-cut.nes");
    EXPECT_FALSE(inspector.inspectFile(cut.string()).valid);

    const qnemu::RomProbeResult missing =
        inspector.inspectFile("qnemu-no-such-rom-file.nes");
    EXPECT_FALSE(missing.valid);
    EXPECT_FALSE(missing.error.empty());

    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    std::filesystem::remove(cut, ignored);
}

}  // namespace qnemuTest
