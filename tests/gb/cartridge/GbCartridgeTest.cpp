/* 
 *  Copyright [2022] <qazxdrcssc2006@163.com>
 */

#ifdef _MSC_VER
#pragma warning( push )
#pragma warning( disable:4275 )
#endif
#include <gtest/gtest.h>
#ifdef _MSC_VER
#pragma warning( pop )
#endif

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>

#include "mock/gb/cartridge/mbc/MockGbMbc.h"
#include "mock/gb/cartridge/mbc/MockGbMbcFactory.h"
#include "qnemu/gb/cartridge/GbCartridge.h"
#include "qnemu/gb/cartridge/mbc/GbMbcFactory.h"
#include "qnemu/gb/const.h"

namespace qnemuTest
{

namespace
{

constexpr std::array<uint8_t, 48> nintendoLogo = {
    0xCE, 0xED, 0x66, 0x66, 0xCC, 0x0D, 0x00, 0x0B, 0x03, 0x73, 0x00, 0x83,
    0x00, 0x0C, 0x00, 0x0D, 0x00, 0x08, 0x11, 0x1F, 0x88, 0x89, 0x00, 0x0E,
    0xDC, 0xCC, 0x6E, 0xE6, 0xDD, 0xDD, 0xD9, 0x99, 0xBB, 0xBB, 0x67, 0x63,
    0x6E, 0x0E, 0xEC, 0xCC, 0xDD, 0xDC, 0x99, 0x9F, 0xBB, 0xB9, 0x33, 0x3E,
};

void writeMenuHeader(std::vector<uint8_t>& buffer, uint8_t type)
{
    const std::size_t footer = buffer.size() - 0x8000;
    std::copy(nintendoLogo.begin(), nintendoLogo.end(), buffer.begin() + footer + 0x104);
    const std::string title = "MMM01 MENU";
    std::copy(title.begin(), title.end(), buffer.begin() + footer + 0x134);
    buffer.at(footer + 0x147) = type;
    buffer.at(footer + 0x148) = 0x00;  // intentionally not the cartridge size
    buffer.at(footer + 0x149) = 0x00;
    buffer.at(footer + 0x14A) = 0x00;
    buffer.at(footer + 0x14B) = 0x01;
    uint8_t checksum = 0;
    for (std::size_t i = 0x134; i <= 0x14C; ++i) {
        checksum = static_cast<uint8_t>(checksum - buffer.at(footer + i) - 1);
    }
    buffer.at(footer + 0x14D) = checksum;
}

}  // namespace

TEST(GbCartridgeTest, TEST1)
{
    const testing::StrictMock<qnemuMock::MockGbMbc> mockGbMbc;
    const testing::StrictMock<qnemuMock::MockGbMbcFactory> mockGbMbcFactory;

    const qnemu::GbCartridge gbCartridge(mockGbMbcFactory);
}

TEST(GbCartridgeTest, ReadHeaderMetadata)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("header.gb"));
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    QByteArray data(0x150, 0);
    const QByteArray title("TETRIS");
    data.replace(0x134, title.size(), title);
    data[0x143] = static_cast<char>(0x80);
    data[0x147] = static_cast<char>(0x00);
    data[0x14A] = static_cast<char>(0x01);
    data[0x14B] = static_cast<char>(0x31);
    ASSERT_EQ(file.write(data), data.size());
    file.close();

    const qnemu::GbCartridgeHeader header =
        qnemu::GbCartridge::readHeader(path.toStdString());
    EXPECT_EQ(header.title, "TETRIS");
    EXPECT_EQ(header.publisher, "Nintendo");
    EXPECT_EQ(header.region, "World");
    EXPECT_TRUE(header.cgb);
    EXPECT_FALSE(header.cgbOnly);
    EXPECT_EQ(header.titleBytes.at(0), static_cast<uint8_t>('T'));
    EXPECT_EQ(header.oldLicensee, 0x31);
    EXPECT_EQ(header.newLicensee.at(0), 0);

    const std::vector<uint8_t> buffer(data.begin(), data.end());
    const qnemu::GbCartridgeHeader memoryHeader =
        qnemu::GbCartridge::readHeader(buffer);
    EXPECT_EQ(memoryHeader.title, header.title);
    EXPECT_EQ(memoryHeader.publisher, header.publisher);
    EXPECT_EQ(memoryHeader.region, header.region);
    EXPECT_EQ(memoryHeader.cgb, header.cgb);
    EXPECT_EQ(memoryHeader.cgbOnly, header.cgbOnly);
}

TEST(GbCartridgeTest, ReadHeaderCgbOnlyFlag)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("cgb-only.gbc"));
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    QByteArray data(0x150, 0);
    data.replace(0x134, 4, QByteArray("CGB!"));
    data[0x143] = static_cast<char>(0xC0);
    data[0x147] = static_cast<char>(0x00);
    data[0x14A] = static_cast<char>(0x01);
    data[0x14B] = static_cast<char>(0x31);
    ASSERT_EQ(file.write(data), data.size());
    file.close();

    const qnemu::GbCartridgeHeader header =
        qnemu::GbCartridge::readHeader(path.toStdString());
    EXPECT_TRUE(header.cgb);
    EXPECT_TRUE(header.cgbOnly);
}

TEST(GbCartridgeTest, LoadsMmm01FooterHeader)
{
    constexpr std::size_t bankCount = 8;
    std::vector<uint8_t> data(bankCount * qnemu::RomBankSize, 0);
    for (std::size_t bank = 0; bank < bankCount; ++bank) {
        data.at(bank * qnemu::RomBankSize + 0x200) = static_cast<uint8_t>(bank);
    }
    writeMenuHeader(data, 0x0B);

    const qnemu::GbCartridgeHeader bufferHeader = qnemu::GbCartridge::readHeader(data);
    EXPECT_EQ(bufferHeader.title, "MMM01 MENU");
    EXPECT_EQ(bufferHeader.type, 0x0B);
    EXPECT_EQ(bufferHeader.publisher, "Nintendo R&D1");

    const qnemu::GbMbcFactory factory;
    qnemu::GbCartridge cartridge(factory);
    ASSERT_NO_THROW(cartridge.load(data));
    const qnemu::GbCartridgeHeader header = cartridge.cartridgeHeader();
    EXPECT_EQ(header.title, "MMM01 MENU");
    EXPECT_EQ(header.type, 0x0B);
    EXPECT_EQ(cartridge.read(0x0200), 6);
    EXPECT_EQ(cartridge.read(0x4200), 7);

    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("menu.gb"));
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    ASSERT_EQ(file.write(reinterpret_cast<const char*>(data.data()),
        static_cast<qint64>(data.size())), static_cast<qint64>(data.size()));
    file.close();

    const qnemu::GbCartridgeHeader fileHeader =
        qnemu::GbCartridge::readHeader(path.toStdString());
    EXPECT_EQ(fileHeader.title, "MMM01 MENU");
    EXPECT_EQ(fileHeader.type, 0x0B);
}

TEST(GbCartridgeTest, LoadsRotatedMmm01Dump)
{
    constexpr std::size_t bankCount = 8;
    std::vector<uint8_t> data(bankCount * qnemu::RomBankSize, 0);
    for (std::size_t bank = 0; bank < bankCount; ++bank) {
        data.at(bank * qnemu::RomBankSize + 0x200) = static_cast<uint8_t>(bank);
    }
    writeMenuHeader(data, 0x0B);
    std::rotate(data.begin(), data.end() - 0x8000, data.end());

    const qnemu::GbMbcFactory factory;
    qnemu::GbCartridge cartridge(factory);
    ASSERT_NO_THROW(cartridge.load(data));
    const qnemu::GbCartridgeHeader header = cartridge.cartridgeHeader();
    EXPECT_EQ(header.title, "MMM01 MENU");
    EXPECT_EQ(header.type, 0x0B);
    EXPECT_EQ(cartridge.read(0x0200), 6);
    EXPECT_EQ(cartridge.read(0x4200), 7);
}

TEST(GbCartridgeTest, LoadsManiMmm01Cartridge)
{
    constexpr std::size_t bankCount = 8;
    std::vector<uint8_t> data(bankCount * qnemu::RomBankSize, 0);
    for (std::size_t bank = 0; bank < bankCount; ++bank) {
        data.at(bank * qnemu::RomBankSize + 0x200) = static_cast<uint8_t>(bank);
    }
    constexpr std::size_t footer = (bankCount - 2) * qnemu::RomBankSize;
    std::copy(nintendoLogo.begin(), nintendoLogo.end(), data.begin() + footer + 0x104);
    const std::string title = "GANBARUGA SET";
    std::copy(title.begin(), title.end(), data.begin() + footer + 0x134);
    data.at(footer + 0x147) = 0x11;  // Header claims MBC3; board is MMM01.
    data.at(footer + 0x148) = 0x00;
    data.at(footer + 0x149) = 0x00;
    data.at(footer + 0x14A) = 0x00;
    data.at(footer + 0x14B) = 0x01;
    data.at(footer + 0x14C) = 0x00;
    uint8_t checksum = 0;
    for (std::size_t i = 0x134; i <= 0x14C; ++i) {
        checksum = static_cast<uint8_t>(checksum - data.at(footer + i) - 1);
    }
    // Tune the revision byte so the header matches the known Mani checksum.
    data.at(footer + 0x14C) = static_cast<uint8_t>(checksum - 0x90);
    data.at(footer + 0x14D) = 0x90;

    const qnemu::GbCartridgeHeader bufferHeader = qnemu::GbCartridge::readHeader(data);
    EXPECT_EQ(bufferHeader.title, "GANBARUGA SET");
    EXPECT_EQ(bufferHeader.type, 0x0B);

    const qnemu::GbMbcFactory factory;
    qnemu::GbCartridge cartridge(factory);
    ASSERT_NO_THROW(cartridge.load(data));
    const qnemu::GbCartridgeHeader header = cartridge.cartridgeHeader();
    EXPECT_EQ(header.title, "GANBARUGA SET");
    EXPECT_EQ(header.type, 0x0B);
    EXPECT_EQ(cartridge.read(0x0200), 6);
    EXPECT_EQ(cartridge.read(0x4200), 7);
    EXPECT_FALSE(cartridge.hasBattery());
}

TEST(GbCartridgeTest, LoadsM161Cartridge)
{
    constexpr std::size_t bankCount = 16;  // 256 KiB = eight 32 KiB banks.
    std::vector<uint8_t> data(bankCount * qnemu::RomBankSize, 0);
    for (std::size_t bank = 0; bank < bankCount; ++bank) {
        data.at(bank * qnemu::RomBankSize + 0x200) = static_cast<uint8_t>(bank);
    }
    std::copy(nintendoLogo.begin(), nintendoLogo.end(), data.begin() + 0x104);
    const std::string title = "TETRIS SET";
    std::copy(title.begin(), title.end(), data.begin() + 0x134);
    data.at(0x146) = 0x03;  // SGB support, as on the Mani 4 in 1 cart.
    data.at(0x147) = 0x10;  // Header says MBC3, board is actually M161.
    data.at(0x148) = 0x03;  // 256 KiB.
    data.at(0x149) = 0x00;  // No SRAM.
    data.at(0x14A) = 0x00;
    data.at(0x14B) = 0x01;
    uint8_t checksum = 0;
    for (std::size_t i = 0x134; i <= 0x14C; ++i) {
        checksum = static_cast<uint8_t>(checksum - data.at(i) - 1);
    }
    data.at(0x14D) = checksum;

    const qnemu::GbCartridgeHeader bufferHeader = qnemu::GbCartridge::readHeader(data);
    EXPECT_EQ(bufferHeader.title, "TETRIS SET");
    EXPECT_EQ(bufferHeader.type, 0x10);

    const qnemu::GbMbcFactory factory;
    qnemu::GbCartridge cartridge(factory);
    ASSERT_NO_THROW(cartridge.load(data));
    const qnemu::GbCartridgeHeader header = cartridge.cartridgeHeader();
    EXPECT_EQ(header.title, "TETRIS SET");
    EXPECT_EQ(header.type, 0x10);

    EXPECT_EQ(cartridge.read(0x0200), 0);
    EXPECT_EQ(cartridge.read(0x4200), 1);
    cartridge.write(0x2000, 0x05);
    EXPECT_EQ(cartridge.read(0x0200), 10);
    EXPECT_EQ(cartridge.read(0x4200), 11);
    cartridge.write(0x2000, 0x02);
    EXPECT_EQ(cartridge.read(0x0200), 10);
    EXPECT_FALSE(cartridge.hasBattery());
    EXPECT_FALSE(cartridge.hasRtc());
}

TEST(GbCartridgeTest, LoadsHuc3Cartridge)
{
    constexpr std::size_t bankCount = 4;
    std::vector<uint8_t> data(bankCount * qnemu::RomBankSize, 0);
    for (std::size_t bank = 0; bank < bankCount; ++bank) {
        data.at(bank * qnemu::RomBankSize + 0x200) = static_cast<uint8_t>(bank);
    }
    std::copy(nintendoLogo.begin(), nintendoLogo.end(), data.begin() + 0x104);
    const std::string title = "ROBOPON";
    std::copy(title.begin(), title.end(), data.begin() + 0x134);
    data.at(0x147) = 0xFE;  // HuC-3
    data.at(0x148) = 0x01;  // 64 KiB
    data.at(0x149) = 0x03;  // 32 KiB RAM
    data.at(0x14A) = 0x01;
    data.at(0x14B) = 0x31;
    uint8_t checksum = 0;
    for (std::size_t i = 0x134; i <= 0x14C; ++i) {
        checksum = static_cast<uint8_t>(checksum - data.at(i) - 1);
    }
    data.at(0x14D) = checksum;

    const qnemu::GbCartridgeHeader bufferHeader = qnemu::GbCartridge::readHeader(data);
    EXPECT_EQ(bufferHeader.title, "ROBOPON");
    EXPECT_EQ(bufferHeader.type, 0xFE);

    const qnemu::GbMbcFactory factory;
    qnemu::GbCartridge cartridge(factory);
    ASSERT_NO_THROW(cartridge.load(data));
    EXPECT_EQ(cartridge.cartridgeHeader().title, "ROBOPON");
    EXPECT_EQ(cartridge.cartridgeHeader().type, 0xFE);
    EXPECT_TRUE(cartridge.hasBattery());
    EXPECT_TRUE(cartridge.hasRtc());
    EXPECT_EQ(cartridge.ramSize(), 0x8000);

    EXPECT_EQ(cartridge.read(0x0200), 0);
    EXPECT_EQ(cartridge.read(0x4200), 1);
    cartridge.write(0x2000, 0x03);
    EXPECT_EQ(cartridge.read(0x4200), 3);

    cartridge.write(0x0000, 0x0B);
    cartridge.write(0xA000, 0x62);
    cartridge.write(0x0000, 0x0D);
    cartridge.write(0xA000, 0xFE);
    cartridge.write(0x0000, 0x0C);
    EXPECT_EQ(cartridge.read(0xA000), 0xE1);
}

TEST(GbCartridgeTest, LoadsGameBoyCameraCartridge)
{
    constexpr std::size_t bankCount = 64;
    std::vector<uint8_t> data(bankCount * qnemu::RomBankSize, 0);
    for (std::size_t bank = 0; bank < bankCount; ++bank) {
        data.at(bank * qnemu::RomBankSize + 0x200) = static_cast<uint8_t>(bank);
    }
    std::copy(nintendoLogo.begin(), nintendoLogo.end(), data.begin() + 0x104);
    const std::string title = "POCKET CAMERA";
    std::copy(title.begin(), title.end(), data.begin() + 0x134);
    data.at(0x143) = 0x00;
    data.at(0x147) = 0xFC;
    data.at(0x148) = 0x05;  // 1 MiB
    data.at(0x149) = 0x04;  // 128 KiB
    data.at(0x14A) = 0x01;
    data.at(0x14B) = 0x33;
    data.at(0x14C) = 0x00;
    uint8_t checksum = 0;
    for (std::size_t i = 0x134; i <= 0x14C; ++i) {
        checksum = static_cast<uint8_t>(checksum - data.at(i) - 1);
    }
    data.at(0x14D) = checksum;

    const qnemu::GbCartridgeHeader bufferHeader = qnemu::GbCartridge::readHeader(data);
    EXPECT_EQ(bufferHeader.title, "POCKET CAMERA");
    EXPECT_EQ(bufferHeader.type, 0xFC);

    const qnemu::GbMbcFactory factory;
    qnemu::GbCartridge cartridge(factory);
    ASSERT_NO_THROW(cartridge.load(data));
    const qnemu::GbCartridgeHeader header = cartridge.cartridgeHeader();
    EXPECT_EQ(header.title, "POCKET CAMERA");
    EXPECT_EQ(header.type, 0xFC);
    EXPECT_TRUE(cartridge.hasBattery());
    EXPECT_FALSE(cartridge.hasRtc());
    EXPECT_EQ(cartridge.ramSize(), 0x20000);

    EXPECT_EQ(cartridge.read(0x4200), 1);
    cartridge.write(0x2000, 0x3F);
    EXPECT_EQ(cartridge.read(0x4200), 0x3F);
    cartridge.write(0x2000, 0x00);
    EXPECT_EQ(cartridge.read(0x4200), 0x00);

    cartridge.write(0x4000, 0x10);
    EXPECT_EQ(cartridge.read(0xA000), 0x00);
    cartridge.write(0xA001, 0x00);
    cartridge.write(0xA002, 0x00);
    cartridge.write(0xA003, 0x00);
    cartridge.write(0xA000, 0x03);
    EXPECT_EQ(cartridge.read(0xA000), 0x03);
    cartridge.write(0xA000, 0x02);
    EXPECT_EQ(cartridge.read(0xA000), 0x02);
}

TEST(GbCartridgeTest, FailedLoadKeepsPreviousCartridge)
{
    constexpr std::size_t bankCount = 2;
    std::vector<uint8_t> data(bankCount * qnemu::RomBankSize, 0);
    for (std::size_t bank = 0; bank < bankCount; ++bank) {
        data.at(bank * qnemu::RomBankSize + 0x200) = static_cast<uint8_t>(bank);
    }
    std::copy(nintendoLogo.begin(), nintendoLogo.end(), data.begin() + 0x104);
    const std::string title = "KEEPME";
    std::copy(title.begin(), title.end(), data.begin() + 0x134);
    data.at(0x143) = 0x80;
    data.at(0x147) = 0x00;
    data.at(0x148) = 0x00;  // 32 KiB
    data.at(0x149) = 0x00;
    data.at(0x14A) = 0x01;
    data.at(0x14B) = 0x31;
    uint8_t checksum = 0;
    for (std::size_t i = 0x134; i <= 0x14C; ++i) {
        checksum = static_cast<uint8_t>(checksum - data.at(i) - 1);
    }
    data.at(0x14D) = checksum;

    const qnemu::GbMbcFactory factory;
    qnemu::GbCartridge cartridge(factory);
    ASSERT_NO_THROW(cartridge.load(data));
    ASSERT_EQ(cartridge.cartridgeHeader().title, "KEEPME");
    ASSERT_EQ(cartridge.read(0x0200), 0);
    ASSERT_EQ(cartridge.read(0x4200), 1);

    const std::vector<uint8_t> truncated(data.begin(), data.begin() + 0x100);
    EXPECT_THROW(cartridge.load(truncated), std::runtime_error);
    EXPECT_EQ(cartridge.cartridgeHeader().title, "KEEPME");
    EXPECT_EQ(cartridge.read(0x0200), 0);
    EXPECT_EQ(cartridge.read(0x4200), 1);

    std::vector<uint8_t> badChecksum = data;
    badChecksum.at(0x14D) ^= 0xFF;
    EXPECT_THROW(cartridge.load(badChecksum), std::runtime_error);
    EXPECT_EQ(cartridge.cartridgeHeader().title, "KEEPME");
    EXPECT_EQ(cartridge.read(0x4200), 1);

    std::vector<uint8_t> unsupported = data;
    unsupported.at(0x147) = 0x55;
    uint8_t unsupportedChecksum = 0;
    for (std::size_t i = 0x134; i <= 0x14C; ++i) {
        unsupportedChecksum = static_cast<uint8_t>(
            unsupportedChecksum - unsupported.at(i) - 1);
    }
    unsupported.at(0x14D) = unsupportedChecksum;
    EXPECT_THROW(cartridge.load(unsupported), std::runtime_error);
    EXPECT_EQ(cartridge.cartridgeHeader().title, "KEEPME");
    EXPECT_EQ(cartridge.cartridgeHeader().type, 0x00);
    EXPECT_EQ(cartridge.read(0x4200), 1);
}

}  // namespace qnemuTest