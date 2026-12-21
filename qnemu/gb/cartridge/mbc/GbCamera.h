/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "qnemu/gb/cartridge/mbc/GbCameraState.h"
#include "qnemu/gb/cartridge/mbc/GbMbcInterface.h"
#include "qnemu/gb/const.h"

namespace qnemu
{

/**
 * Game Boy Camera (POCKET CAMERA) controller.
 *
 * The mapper behaves like an MBC3-style cartridge with 6-bit ROM banking and
 * 16 RAM banks (128 KiB photo/save SRAM), plus the M64282FP sensor register
 * window at A000-A035 when bit 4 of the RAM-bank register is set.  Writing
 * bit 0 of A000 starts a capture; bit 0 reads 1 while the capture is running.
 * During a capture, and only during it, cartridge RAM reads return 0x00 and
 * writes are ignored.  A capture can be paused by clearing bit 0 and resumed
 * with the parameters latched when it first started.
 *
 * The host supplies a 128x112 grayscale image through CameraState.  The
 * cartridge pads it to the sensor's 128x128 frame (the visible photo is lines
 * 8-119), applies the emulated sensor pipeline (exposure, gain, edge mode,
 * offset, comparator matrix) and writes 16x16 tiles to SRAM bank 0.
 */
class GbCamera : public GbMbcInterface
{
public:
    static constexpr uint16_t ramEnableAddress = 0x0000;
    static constexpr uint16_t romBankNumberAddress = 0x2000;
    static constexpr uint16_t ramBankOrCameraAddress = 0x4000;
    static constexpr uint16_t ramBankOrCameraEnd = 0x5FFF;
    static constexpr uint16_t externalRamStart = 0xA000;
    static constexpr uint16_t externalRamEnd = 0xBFFF;

    static constexpr uint8_t cameraRegisterSelectBit = 0x10;
    static constexpr std::size_t cameraRegisterCount = 0x36;
    static constexpr std::size_t frameBytes = 0x1000;
    static constexpr int frameWidth = 128;
    static constexpr int frameHeight = 128;
    static constexpr int visibleTop = 8;

    GbCamera() = delete;
    GbCamera(std::vector<std::array<uint8_t, RomBankSize>>&& romBanks,
        std::vector<std::array<uint8_t, RamBankSize>>&& ramBanks, uint8_t type,
        std::shared_ptr<CameraState> camera = nullptr);
    ~GbCamera() override = default;

    uint8_t read(uint16_t address) const override;
    void write(uint16_t address, const uint8_t value) override;
    void step() override;
    void reset() override;

    bool hasBattery() const override;
    std::size_t ramSize() const override;
    std::vector<uint8_t> dumpRam() const override;
    void loadRam(const std::vector<uint8_t>& data) override;

    /// Total capture time in T-cycles for the supplied register 1 and exposure.
    static uint64_t captureTCycles(uint8_t reg1, uint16_t exposure);

    bool isCapturing() const { return busy_; }
    bool isCapturePaused() const { return captureActive_ && !busy_; }

private:
    void writeControl(uint8_t value);
    void startCapture();
    void completeCapture();
    void renderFrame(std::array<uint8_t, RamBankSize>& bank) const;

    std::vector<std::array<uint8_t, RomBankSize>> romBanks;
    std::vector<std::array<uint8_t, RamBankSize>> ramBanks;
    uint8_t type;
    std::shared_ptr<CameraState> camera;

    bool ramWritable_ = false;
    uint8_t romBankNumber_ = 1;
    uint8_t ramBankNumber_ = 0;
    bool cameraRegistersSelected_ = false;

    std::array<uint8_t, cameraRegisterCount> registers_ {};
    std::array<uint8_t, cameraRegisterCount> latchedRegisters_ {};
    std::vector<uint8_t> capturedImage_;

    bool captureActive_ = false;
    bool busy_ = false;
    uint64_t remainingCycles_ = 0;
};

}  // namespace qnemu
