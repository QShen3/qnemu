/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "qnemu/gb/cartridge/mbc/GbCamera.h"
#include "qnemu/gb/cartridge/mbc/GbCameraState.h"
#include "qnemu/gb/const.h"

namespace qnemuTest
{

namespace
{

using RomBanks = std::vector<std::array<uint8_t, qnemu::RomBankSize>>;
using RamBanks = std::vector<std::array<uint8_t, qnemu::RamBankSize>>;

RomBanks makeRomBanks(std::size_t count)
{
    RomBanks banks(count);
    for (std::size_t bank = 0; bank < count; ++bank) {
        banks.at(bank).fill(static_cast<uint8_t>(bank));
    }
    return banks;
}

RamBanks makeRamBanks(std::size_t count)
{
    return RamBanks(count);
}

std::shared_ptr<qnemu::CameraState> makeCamera(const std::vector<uint8_t>& pixels)
{
    auto camera = std::make_shared<qnemu::CameraState>();
    camera->setImage(pixels);
    return camera;
}

void enableRam(qnemu::GbCamera& camera)
{
    camera.write(0x0000, 0x0A);
}

void selectCameraRegisters(qnemu::GbCamera& camera)
{
    camera.write(qnemu::GbCamera::ramBankOrCameraAddress, 0x10);
}

void selectRamBank(qnemu::GbCamera& camera, uint8_t bank)
{
    camera.write(qnemu::GbCamera::ramBankOrCameraAddress, bank);
}

void fillMatrix(qnemu::GbCamera& camera, uint8_t value)
{
    for (std::size_t index = 0; index < 48; ++index) {
        camera.write(static_cast<uint16_t>(0xA006 + index), value);
    }
}

void runCapture(qnemu::GbCamera& camera, uint8_t reg1, uint16_t exposure)
{
    selectCameraRegisters(camera);
    camera.write(0xA001, reg1);
    camera.write(0xA002, static_cast<uint8_t>(exposure >> 8));
    camera.write(0xA003, static_cast<uint8_t>(exposure & 0xFF));
    camera.write(0xA000, 0x03);
    const uint64_t cycles = qnemu::GbCamera::captureTCycles(reg1, exposure);
    for (uint64_t cycle = 0; cycle < cycles; ++cycle) {
        camera.step();
    }
}

}  // namespace

TEST(GbCameraTest, RomAndRamBankingAndRegisterWindow)
{
    qnemu::GbCamera camera(makeRomBanks(64), makeRamBanks(16), 0xFC, makeCamera({}));

    EXPECT_EQ(camera.read(0x0000), 0x00);
    EXPECT_EQ(camera.read(0x4000), 0x01);
    camera.write(qnemu::GbCamera::romBankNumberAddress, 0x00);
    EXPECT_EQ(camera.read(0x4000), 0x00);
    camera.write(qnemu::GbCamera::romBankNumberAddress, 0x42);
    EXPECT_EQ(camera.read(0x4000), 0x02);
    camera.write(qnemu::GbCamera::romBankNumberAddress, 0x3F);
    EXPECT_EQ(camera.read(0x4000), 0x3F);

    selectRamBank(camera, 0x03);
    EXPECT_EQ(camera.read(0xA123), 0x00);
    camera.write(0xA123, 0x55);
    EXPECT_EQ(camera.read(0xA123), 0x00);

    enableRam(camera);
    camera.write(0xA123, 0x55);
    EXPECT_EQ(camera.read(0xA123), 0x55);
    camera.write(0x0000, 0x00);
    EXPECT_EQ(camera.read(0xA123), 0x55);
    camera.write(0xA123, 0xAA);
    EXPECT_EQ(camera.read(0xA123), 0x55);

    selectCameraRegisters(camera);
    EXPECT_EQ(camera.read(0xA000), 0x00);
    camera.write(0xA001, 0xAB);
    camera.write(0xA035, 0xCD);
    EXPECT_EQ(camera.read(0xA001), 0x00);
    EXPECT_EQ(camera.read(0xA035), 0x00);
    EXPECT_EQ(camera.read(0xA081), 0x00);
    camera.write(0xA080, 0x06);
    EXPECT_EQ(camera.read(0xA000), 0x06);
    EXPECT_EQ(camera.read(0xA100), 0x06);
    EXPECT_EQ(camera.read(0xA036), 0x00);

    camera.reset();
    selectRamBank(camera, 0x03);
    EXPECT_EQ(camera.read(0xA123), 0x55);
    camera.write(0xA123, 0xAA);
    EXPECT_EQ(camera.read(0xA123), 0x55);
    selectCameraRegisters(camera);
    EXPECT_EQ(camera.read(0xA000), 0x00);
    camera.write(0x2000, 0x05);
    EXPECT_EQ(camera.read(0x4000), 0x05);
}

TEST(GbCameraTest, CaptureBusyTimingAndRamLockout)
{
    auto cameraState = makeCamera(std::vector<uint8_t>(qnemu::CameraState::pixelCount, 128));
    qnemu::GbCamera camera(makeRomBanks(64), makeRamBanks(16), 0xFC, cameraState);

    selectCameraRegisters(camera);
    camera.write(0xA001, 0x00);
    camera.write(0xA002, 0x00);
    camera.write(0xA003, 0x10);
    fillMatrix(camera, 0x80);

    enableRam(camera);
    selectRamBank(camera, 0);
    camera.write(0xA100, 0xAA);
    EXPECT_EQ(camera.read(0xA100), 0xAA);

    selectCameraRegisters(camera);
    camera.write(0xA000, 0x03);
    EXPECT_EQ(camera.read(0xA000), 0x03);

    selectRamBank(camera, 0);
    EXPECT_EQ(camera.read(0xA100), 0x00);
    camera.write(0xA100, 0x55);
    EXPECT_EQ(camera.read(0xA100), 0x00);

    const uint64_t total = qnemu::GbCamera::captureTCycles(0x00, 0x0010);
    EXPECT_EQ(total, 4ULL * (32446ULL + 512ULL + 16ULL * 0x10ULL));
    for (uint64_t cycle = 1; cycle < total; ++cycle) {
        camera.step();
    }
    selectCameraRegisters(camera);
    EXPECT_EQ(camera.read(0xA000), 0x03);
    camera.step();
    EXPECT_EQ(camera.read(0xA000), 0x02);
    EXPECT_FALSE(camera.isCapturing());
    EXPECT_FALSE(camera.isCapturePaused());

    EXPECT_EQ(qnemu::GbCamera::captureTCycles(0x80, 0),
        4ULL * (32446ULL + 16ULL * 0ULL));
    EXPECT_EQ(qnemu::GbCamera::captureTCycles(0x80, 0x1000),
        4ULL * (32446ULL + 16ULL * 0x1000ULL));
}

TEST(GbCameraTest, PauseResumeUsesLatchedParametersAndSnapshot)
{
    auto cameraState = makeCamera(std::vector<uint8_t>(qnemu::CameraState::pixelCount, 0));
    qnemu::GbCamera camera(makeRomBanks(64), makeRamBanks(16), 0xFC, cameraState);

    selectCameraRegisters(camera);
    camera.write(0xA001, 0x00);
    camera.write(0xA002, 0x10);
    camera.write(0xA003, 0x00);
    camera.write(0xA004, 0x03);
    camera.write(0xA005, 0x80);
    fillMatrix(camera, 0x80);
    camera.write(0xA000, 0x03);

    const uint64_t total = qnemu::GbCamera::captureTCycles(0x00, 0x1000);
    for (uint64_t cycle = 0; cycle < 1000; ++cycle) {
        camera.step();
    }
    camera.write(0xA000, 0x02);
    EXPECT_TRUE(camera.isCapturePaused());
    EXPECT_EQ(camera.read(0xA000), 0x02);

    cameraState->setImage(std::vector<uint8_t>(qnemu::CameraState::pixelCount, 255));
    camera.write(0xA001, 0x80);
    camera.write(0xA002, 0x00);
    camera.write(0xA003, 0x00);
    fillMatrix(camera, 0x00);
    camera.write(0xA000, 0x03);
    EXPECT_TRUE(camera.isCapturing());

    for (uint64_t cycle = 1000; cycle + 1 < total; ++cycle) {
        camera.step();
    }
    EXPECT_TRUE(camera.isCapturing());
    camera.step();
    EXPECT_FALSE(camera.isCapturing());

    selectRamBank(camera, 0);
    EXPECT_EQ(camera.read(0xA100), 0xFF);
    EXPECT_EQ(camera.read(0xA101), 0xFF);
}

TEST(GbCameraTest, RendersImageWithThresholdMatrixAndInvert)
{
    std::vector<uint8_t> pixels(qnemu::CameraState::pixelCount, 0);
    for (int y = 0; y < qnemu::CameraState::height; ++y) {
        for (int x = 64; x < qnemu::CameraState::width; ++x) {
            pixels.at(static_cast<std::size_t>(y) * qnemu::CameraState::width
                + static_cast<std::size_t>(x)) = 255;
        }
    }
    qnemu::GbCamera camera(makeRomBanks(64), makeRamBanks(16), 0xFC, makeCamera(pixels));

    selectCameraRegisters(camera);
    camera.write(0xA004, 0x03);
    camera.write(0xA005, 0x80);
    fillMatrix(camera, 0x80);
    runCapture(camera, 0x00, 0x1000);

    selectRamBank(camera, 0);
    EXPECT_EQ(camera.read(0xA000), 0xFF);
    EXPECT_EQ(camera.read(0xA001), 0xFF);
    EXPECT_EQ(camera.read(0xA080), 0x00);
    EXPECT_EQ(camera.read(0xA081), 0x00);
    EXPECT_EQ(camera.read(0xA100), 0xFF);
    EXPECT_EQ(camera.read(0xA101), 0xFF);
    EXPECT_EQ(camera.read(0xA180), 0x00);
    EXPECT_EQ(camera.read(0xA181), 0x00);

    selectCameraRegisters(camera);
    camera.write(0xA004, 0x0B);
    runCapture(camera, 0x00, 0x1000);
    selectRamBank(camera, 0);
    EXPECT_EQ(camera.read(0xA100), 0x00);
    EXPECT_EQ(camera.read(0xA180), 0xFF);

    selectCameraRegisters(camera);
    camera.write(0xA004, 0x03);
    fillMatrix(camera, 0xFF);
    runCapture(camera, 0x00, 0x1000);
    selectRamBank(camera, 0);
    EXPECT_EQ(camera.read(0xA100), 0xFF);
    EXPECT_EQ(camera.read(0xA180), 0xFF);

    selectCameraRegisters(camera);
    fillMatrix(camera, 0x00);
    runCapture(camera, 0x00, 0x1000);
    selectRamBank(camera, 0);
    EXPECT_EQ(camera.read(0xA100), 0x00);
    EXPECT_EQ(camera.read(0xA180), 0x00);
}

TEST(GbCameraTest, SavesRamRoundTrip)
{
    qnemu::GbCamera camera(makeRomBanks(64), makeRamBanks(16), 0xFC, makeCamera({}));
    EXPECT_TRUE(camera.hasBattery());
    EXPECT_EQ(camera.ramSize(), 0x20000);

    enableRam(camera);
    selectRamBank(camera, 0);
    camera.write(0xA010, 0x12);
    selectRamBank(camera, 15);
    camera.write(0xA010, 0x34);

    const std::vector<uint8_t> dump = camera.dumpRam();
    ASSERT_EQ(dump.size(), 0x20000);
    EXPECT_EQ(dump.at(0x10), 0x12);
    EXPECT_EQ(dump.at(15 * qnemu::RamBankSize + 0x10), 0x34);

    qnemu::GbCamera restored(makeRomBanks(64), makeRamBanks(16), 0xFC, makeCamera({}));
    restored.loadRam(dump);
    restored.reset();
    selectRamBank(restored, 0);
    EXPECT_EQ(restored.read(0xA010), 0x12);
    selectRamBank(restored, 15);
    EXPECT_EQ(restored.read(0xA010), 0x34);
}

}  // namespace qnemuTest
