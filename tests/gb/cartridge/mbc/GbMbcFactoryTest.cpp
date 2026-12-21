/* 
 *  Copyright [2022] <qazxdrcssc2006@163.com>
 */

#include <algorithm>
#include <array>
#include <cstdint>
#include <tuple>
#include <typeindex>
#include <typeinfo>
#include <utility>
#include <vector>

#ifdef _MSC_VER
#pragma warning( push )
#pragma warning( disable:4275 )
#endif
#include <gtest/gtest.h>
#ifdef _MSC_VER
#pragma warning( pop )
#endif

#include "qnemu/gb/cartridge/mbc/GbCamera.h"
#include "qnemu/gb/cartridge/mbc/GbCircuitMbc.h"
#include "qnemu/gb/cartridge/mbc/GbHuc1.h"
#include "qnemu/gb/cartridge/mbc/GbHuc3.h"
#include "qnemu/gb/cartridge/mbc/GbM161.h"
#include "qnemu/gb/cartridge/mbc/GbMbc1.h"
#include "qnemu/gb/cartridge/mbc/GbMbc1M.h"
#include "qnemu/gb/cartridge/mbc/GbMbc2.h"
#include "qnemu/gb/cartridge/mbc/GbMbc3.h"
#include "qnemu/gb/cartridge/mbc/GbMbc30.h"
#include "qnemu/gb/cartridge/mbc/GbMbc5.h"
#include "qnemu/gb/cartridge/mbc/GbMbc6.h"
#include "qnemu/gb/cartridge/mbc/GbMbc7.h"
#include "qnemu/gb/cartridge/mbc/GbMmm01.h"
#include "qnemu/gb/cartridge/mbc/GbTama5.h"
#include "qnemu/gb/cartridge/mbc/GbMbcFactory.h"
#include "qnemu/gb/cartridge/mbc/GbMbcFactoryInterface.h"
#include "qnemu/gb/const.h"
#include "qnemu/gb/infrared/GbLocalInfraredLink.h"

namespace qnemuTest
{

const std::tuple<uint8_t, size_t> typesOfMbc[] = {
    {0x0, typeid(qnemu::GbCircuitMbc).hash_code()},
    {0x8, typeid(qnemu::GbCircuitMbc).hash_code()},
    {0x9, typeid(qnemu::GbCircuitMbc).hash_code()},
    {0x1, typeid(qnemu::GbMbc1).hash_code()},
    {0x2, typeid(qnemu::GbMbc1).hash_code()},
    {0x3, typeid(qnemu::GbMbc1).hash_code()},
    {0x5, typeid(qnemu::GbMbc2).hash_code()},
    {0x6, typeid(qnemu::GbMbc2).hash_code()},
    {0xB, typeid(qnemu::GbMmm01).hash_code()},
    {0xC, typeid(qnemu::GbMmm01).hash_code()},
    {0xD, typeid(qnemu::GbMmm01).hash_code()},
    {0xF, typeid(qnemu::GbMbc3).hash_code()},
    {0x10, typeid(qnemu::GbMbc3).hash_code()},
    {0x11, typeid(qnemu::GbMbc3).hash_code()},
    {0x12, typeid(qnemu::GbMbc3).hash_code()},
    {0x13, typeid(qnemu::GbMbc3).hash_code()},
    {0x19, typeid(qnemu::GbMbc5).hash_code()},
    {0x1A, typeid(qnemu::GbMbc5).hash_code()},
    {0x1B, typeid(qnemu::GbMbc5).hash_code()},
    {0x1C, typeid(qnemu::GbMbc5).hash_code()},
    {0x1D, typeid(qnemu::GbMbc5).hash_code()},
    {0x1E, typeid(qnemu::GbMbc5).hash_code()},
    {0x20, typeid(qnemu::GbMbc6).hash_code()},
    {0x22, typeid(qnemu::GbMbc7).hash_code()},
    {0xFC, typeid(qnemu::GbCamera).hash_code()},
    {0xFD, typeid(qnemu::GbTama5).hash_code()},
    {0xFE, typeid(qnemu::GbHuc3).hash_code()},
    {0xFF, typeid(qnemu::GbHuc1).hash_code()},
};

class GbMbcFactoryTest : public testing::TestWithParam<std::tuple<uint8_t, size_t>>
{
public:
    GbMbcFactoryTest() {}
};

TEST_P(GbMbcFactoryTest, CreateMbc)
{
    const qnemu::GbMbcFactory gbMbcFactory;
    std::vector<std::array<uint8_t, qnemu::RomBankSize>> romBanks;
    std::vector<std::array<uint8_t, qnemu::RamBankSize>> ramBanks;
    auto [ type, typeHash ] = GetParam();
    auto mbc = gbMbcFactory.create(std::move(romBanks), std::move(ramBanks), type);
    const auto* mbc_pointer = mbc.get();
    EXPECT_EQ(typeid(*mbc_pointer).hash_code(), typeHash);
}

#if defined(__GNUC__) && !defined(__llvm__) && __GNUC__ < 9
INSTANTIATE_TEST_CASE_P(GbMbcFactoryCreate, GbMbcFactoryTest, testing::ValuesIn(typesOfMbc));
#else
INSTANTIATE_TEST_SUITE_P(GbMbcFactoryCreate, GbMbcFactoryTest, testing::ValuesIn(typesOfMbc));
#endif

TEST_F(GbMbcFactoryTest, DetectsMbc1Multicart)
{
    const qnemu::GbMbcFactory gbMbcFactory;
    std::vector<std::array<uint8_t, qnemu::RomBankSize>> romBanks(64);
    const std::array<uint8_t, 8> logoPrefix = {
        0xCE, 0xED, 0x66, 0x66, 0xCC, 0x0D, 0x00, 0x0B,
    };
    std::copy(logoPrefix.begin(), logoPrefix.end(), romBanks.at(0x10).begin() + 0x104);

    auto mbc = gbMbcFactory.create(
        std::move(romBanks), std::vector<std::array<uint8_t, qnemu::RamBankSize>>(), 0x1);
    EXPECT_NE(dynamic_cast<qnemu::GbMbc1M*>(mbc.get()), nullptr);
}

TEST_F(GbMbcFactoryTest, DetectsMbc30)
{
    const qnemu::GbMbcFactory gbMbcFactory;
    std::vector<std::array<uint8_t, qnemu::RomBankSize>> romBanks(256);
    std::vector<std::array<uint8_t, qnemu::RamBankSize>> ramBanks(8);

    auto mbc = gbMbcFactory.create(std::move(romBanks), std::move(ramBanks), 0x10);
    EXPECT_NE(dynamic_cast<qnemu::GbMbc30*>(mbc.get()), nullptr);
}

namespace
{

void writeValidHeaderChecksum(std::array<uint8_t, qnemu::RomBankSize>& bank)
{
    uint8_t checksum = 0;
    for (std::size_t i = 0x134; i <= 0x14C; ++i) {
        checksum = static_cast<uint8_t>(checksum - bank.at(i) - 1);
    }
    bank.at(0x14D) = checksum;
}

}  // namespace

TEST_F(GbMbcFactoryTest, DetectsKnownM161Cartridge)
{
    const qnemu::GbMbcFactory gbMbcFactory;
    std::vector<std::array<uint8_t, qnemu::RomBankSize>> romBanks(16);
    auto& header = romBanks.front();
    static constexpr std::array<uint8_t, 10> title = {
        'T', 'E', 'T', 'R', 'I', 'S', ' ', 'S', 'E', 'T',
    };
    std::copy(title.begin(), title.end(), header.begin() + 0x134);
    header.at(0x147) = 0x10;
    header.at(0x148) = 0x03;
    header.at(0x149) = 0x00;
    writeValidHeaderChecksum(header);

    auto mbc = gbMbcFactory.create(
        std::move(romBanks), std::vector<std::array<uint8_t, qnemu::RamBankSize>>(), 0x10);
    EXPECT_NE(dynamic_cast<qnemu::GbM161*>(mbc.get()), nullptr);
}

TEST_F(GbMbcFactoryTest, DetectsM161FromSecondBankHeader)
{
    const qnemu::GbMbcFactory gbMbcFactory;
    std::vector<std::array<uint8_t, qnemu::RomBankSize>> romBanks(16);
    auto& header = romBanks.front();
    static constexpr std::array<uint8_t, 11> title = {
        'M', 'U', 'L', 'T', 'I', 'G', 'A', 'M', 'E', 'S', ' ',
    };
    std::copy(title.begin(), title.end(), header.begin() + 0x134);
    header.at(0x147) = 0x10;
    header.at(0x148) = 0x03;
    header.at(0x149) = 0x00;
    writeValidHeaderChecksum(header);

    auto& secondHeader = romBanks.at(2);
    std::copy(title.begin(), title.end(), secondHeader.begin() + 0x134);
    secondHeader.at(0x147) = 0x00;
    secondHeader.at(0x148) = 0x00;
    writeValidHeaderChecksum(secondHeader);

    auto mbc = gbMbcFactory.create(
        std::move(romBanks), std::vector<std::array<uint8_t, qnemu::RamBankSize>>(), 0x10);
    EXPECT_NE(dynamic_cast<qnemu::GbM161*>(mbc.get()), nullptr);
}

TEST_F(GbMbcFactoryTest, CreateMbcWithInvalidType)
{
    const qnemu::GbMbcFactory gbMbcFactory;
    EXPECT_THROW({
        try {
            gbMbcFactory.create(std::vector<std::array<uint8_t, qnemu::RomBankSize>>(), std::vector<std::array<uint8_t, qnemu::RamBankSize>>(), 0x21);
        }
        catch(const std::runtime_error& e) {
            EXPECT_STREQ(e.what(), "This game is not supported!");
            throw;
        }
    }, std::runtime_error);
}

TEST_F(GbMbcFactoryTest, PassesInfraredLinkToHucCartridges)
{
    const auto [firstLink, secondLink] = qnemu::createLocalInfraredLinkPair();
    const qnemu::GbMbcFactory firstFactory(nullptr, nullptr, firstLink);
    const qnemu::GbMbcFactory secondFactory(nullptr, nullptr, secondLink);

    auto sender = firstFactory.create({}, {}, 0xFF);
    auto receiver = secondFactory.create({}, {}, 0xFE);
    sender->write(0x0000, 0x0E);
    receiver->write(0x0000, 0x0E);
    EXPECT_EQ(receiver->read(0xA000), 0xC0);

    sender->write(0xA000, 0x01);
    EXPECT_EQ(receiver->read(0xA000), 0xC1);
    sender->write(0xA000, 0x00);
    EXPECT_EQ(receiver->read(0xA000), 0xC0);
}

}  // namespace qnemuTest
