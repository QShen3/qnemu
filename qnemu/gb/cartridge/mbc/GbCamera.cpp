/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/gb/cartridge/mbc/GbCamera.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace qnemu
{

namespace
{

constexpr double exposureReference = 0x1000;
constexpr double sensorSignalVolts = 0.030;
constexpr double darkCurrentVoltsPerSecond = 0.011;
constexpr double fixedOutputShiftVolts = 0.028;
constexpr double zeroPointClampShiftVolts = 0.25;
constexpr double thresholdScaleVolts = 3.0;
constexpr double exposureSecondsPerStep = 16.0 / 1048576.0;
constexpr double edgeRatioTable[8] = {0.5, 0.75, 1.0, 1.25, 2.0, 3.0, 4.0, 5.0};
constexpr double gainDbTable[16] = {
    14.0, 15.5, 17.0, 18.5, 20.0, 21.5, 23.0, 24.5,
    26.0, 29.0, 32.0, 35.0, 38.0, 41.0, 45.5, 51.5,
};

double gainFromRegister(uint8_t reg1)
{
    double decibels = gainDbTable[reg1 & 0x0F];
    if ((reg1 & 0x10) != 0) {
        decibels += 6.0;
    }
    return std::pow(10.0, decibels / 20.0);
}

std::size_t pixelIndex(int x, int y)
{
    return static_cast<std::size_t>(y) * GbCamera::frameWidth + static_cast<std::size_t>(x);
}

double sampleField(const std::array<double, GbCamera::frameWidth * GbCamera::frameHeight>& field,
    int x, int y)
{
    x = std::clamp(x, 0, GbCamera::frameWidth - 1);
    y = std::clamp(y, 0, GbCamera::frameHeight - 1);
    return field.at(pixelIndex(x, y));
}

}  // namespace

GbCamera::GbCamera(std::vector<std::array<uint8_t, RomBankSize>>&& romBanks,
        std::vector<std::array<uint8_t, RamBankSize>>&& ramBanks, uint8_t type,
        std::shared_ptr<CameraState> cameraState) :
    romBanks(std::move(romBanks)),
    ramBanks(std::move(ramBanks)),
    type(type),
    camera(cameraState ? std::move(cameraState) : std::make_shared<CameraState>()),
    capturedImage_(CameraState::pixelCount, 0)
{
    GbCamera::reset();
}

uint64_t GbCamera::captureTCycles(uint8_t reg1, uint16_t exposure)
{
    const bool nBit = (reg1 & 0x80) != 0;
    const uint64_t mCycles = 32446 + (nBit ? 0 : 512)
        + 16ULL * static_cast<uint64_t>(exposure);
    // The cartridge PHI clock is 1.048576 MHz; one M-cycle is four T-cycles
    // of the 4.194304 MHz CPU/peripheral clock.
    return mCycles * 4;
}

uint8_t GbCamera::read(uint16_t address) const
{
    if (address <= MemoryRomBank01End) {
        if (romBanks.empty()) {
            return 0xFF;
        }
        if (address <= MemoryRomBank00End) {
            return romBanks.at(0).at(address);
        }
        const uint8_t bank = static_cast<uint8_t>(romBankNumber_ & 0x3F);
        const std::size_t index = static_cast<std::size_t>(bank)
            & (romBanks.size() - 1);
        return romBanks.at(index).at(address - MemoryRomBank01Start);
    }

    if (address >= externalRamStart && address <= externalRamEnd) {
        if (cameraRegistersSelected_) {
            const uint8_t offset = static_cast<uint8_t>(address & 0x7F);
            if (offset == 0) {
                return static_cast<uint8_t>((registers_[0] & 0x06)
                    | (busy_ ? 0x01 : 0x00));
            }
            return 0x00;
        }

        if (busy_) {
            return 0x00;
        }
        if (ramBanks.empty()) {
            return 0xFF;
        }
        const uint8_t bank = static_cast<uint8_t>(ramBankNumber_
            & static_cast<uint8_t>(ramBanks.size() - 1));
        return ramBanks.at(bank).at(address - externalRamStart);
    }

    assert(false && "Wrong address");
    return 0xFF;
}

void GbCamera::write(uint16_t address, const uint8_t value)
{
    if (address < romBankNumberAddress) {
        ramWritable_ = (value & 0x0F) == 0x0A;
        return;
    }
    if (address < ramBankOrCameraAddress) {
        romBankNumber_ = static_cast<uint8_t>(value & 0x3F);
        return;
    }
    if (address <= ramBankOrCameraEnd) {
        ramBankNumber_ = static_cast<uint8_t>(value & 0x0F);
        cameraRegistersSelected_ = (value & cameraRegisterSelectBit) != 0;
        return;
    }
    if (address <= MemoryRomBank01End) {
        return;
    }

    if (address >= externalRamStart && address <= externalRamEnd) {
        if (cameraRegistersSelected_) {
            const uint8_t offset = static_cast<uint8_t>(address & 0x7F);
            if (offset >= cameraRegisterCount) {
                return;
            }
            if (offset == 0) {
                writeControl(value);
            } else {
                registers_.at(offset) = value;
            }
            return;
        }

        if (busy_ || !ramWritable_ || ramBanks.empty()) {
            return;
        }
        const uint8_t bank = static_cast<uint8_t>(ramBankNumber_
            & static_cast<uint8_t>(ramBanks.size() - 1));
        ramBanks.at(bank).at(address - externalRamStart) = value;
        return;
    }

    assert(false && "Wrong address");
}

void GbCamera::writeControl(uint8_t value)
{
    const uint8_t control = static_cast<uint8_t>(value & 0x07);
    const bool run = (control & 0x01) != 0;
    registers_.at(0) = control;

    if (run) {
        if (!captureActive_) {
            startCapture();
        } else if (!busy_) {
            busy_ = true;
        }
    } else if (busy_) {
        busy_ = false;
    }
}

void GbCamera::startCapture()
{
    latchedRegisters_ = registers_;
    capturedImage_ = camera ? camera->image() : std::vector<uint8_t>(CameraState::pixelCount, 0);
    const uint8_t reg1 = latchedRegisters_.at(1);
    const uint16_t exposure = static_cast<uint16_t>(
        (static_cast<uint16_t>(latchedRegisters_.at(2)) << 8)
        | latchedRegisters_.at(3));
    remainingCycles_ = captureTCycles(reg1, exposure);
    captureActive_ = true;
    busy_ = true;
}

void GbCamera::step()
{
    if (!busy_) {
        return;
    }
    if (remainingCycles_ > 1) {
        --remainingCycles_;
        return;
    }
    remainingCycles_ = 0;
    completeCapture();
}

void GbCamera::completeCapture()
{
    if (!ramBanks.empty()) {
        renderFrame(ramBanks.at(0));
    }
    busy_ = false;
    captureActive_ = false;
    remainingCycles_ = 0;
}

void GbCamera::reset()
{
    ramWritable_ = false;
    romBankNumber_ = 1;
    ramBankNumber_ = 0;
    cameraRegistersSelected_ = false;
    registers_.fill(0);
    latchedRegisters_.fill(0);
    captureActive_ = false;
    busy_ = false;
    remainingCycles_ = 0;
}

bool GbCamera::hasBattery() const
{
    return type == 0xFC;
}

std::size_t GbCamera::ramSize() const
{
    return ramBanks.size() * RamBankSize;
}

std::vector<uint8_t> GbCamera::dumpRam() const
{
    std::vector<uint8_t> data;
    data.reserve(ramSize());
    for (const auto& bank : ramBanks) {
        data.insert(data.end(), bank.begin(), bank.end());
    }
    return data;
}

void GbCamera::loadRam(const std::vector<uint8_t>& data)
{
    std::size_t offset = 0;
    for (auto& bank : ramBanks) {
        for (auto& byte : bank) {
            byte = offset < data.size() ? data.at(offset++) : 0xFF;
        }
    }
}

void GbCamera::renderFrame(std::array<uint8_t, RamBankSize>& bank) const
{
    using Field = std::array<double, frameWidth * frameHeight>;
    constexpr int width = frameWidth;
    constexpr int height = frameHeight;

    const uint8_t reg1 = latchedRegisters_.at(1);
    const uint16_t exposure = static_cast<uint16_t>(
        (static_cast<uint16_t>(latchedRegisters_.at(2)) << 8)
        | latchedRegisters_.at(3));
    const uint8_t reg7 = latchedRegisters_.at(4);
    const uint8_t sensorReg0 = latchedRegisters_.at(5);

    const bool invert = (reg7 & 0x08) != 0;
    const double exposureSeconds = static_cast<double>(exposure) * exposureSecondsPerStep;
    const double exposureFactor = static_cast<double>(exposure) / exposureReference;
    const double darkCurrent = darkCurrentVoltsPerSecond * exposureSeconds;

    Field field {};
    for (int y = 0; y < height; ++y) {
        const int sourceY = std::clamp(y - visibleTop, 0, CameraState::height - 1);
        for (int x = 0; x < width; ++x) {
            uint8_t gray = 0;
            if (capturedImage_.size() == CameraState::pixelCount) {
                gray = capturedImage_.at(
                    static_cast<std::size_t>(sourceY) * CameraState::width
                    + static_cast<std::size_t>(x));
            }
            if (invert) {
                gray = static_cast<uint8_t>(255 - gray);
            }
            const double signal = (static_cast<double>(gray) / 255.0)
                * sensorSignalVolts * exposureFactor;
            field.at(pixelIndex(x, y)) = signal + darkCurrent;
        }
    }

    const bool nBit = (reg1 & 0x80) != 0;
    const uint8_t vh = static_cast<uint8_t>((reg1 >> 5) & 0x03);
    const uint8_t edgeSetting = static_cast<uint8_t>((reg7 >> 4) & 0x07);
    const bool edgeExtraction = (reg7 & 0x80) != 0;
    const double alpha = edgeRatioTable[edgeSetting];

    const auto applyEdge = [&](Field& source, Field& destination, uint8_t mode) {
        destination = source;
        if (mode == 0) {
            return;
        }
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const double px = sampleField(source, x, y);
                double value = 0.0;
                if (mode == 1) {
                    const double left = sampleField(source, x - 1, y);
                    const double right = sampleField(source, x + 1, y);
                    value = (2.0 * px - left - right) * alpha;
                } else if (mode == 2) {
                    const double up = sampleField(source, x, y - 1);
                    const double down = sampleField(source, x, y + 1);
                    value = (2.0 * px - up - down) * alpha;
                } else {
                    const double up = sampleField(source, x, y - 1);
                    const double down = sampleField(source, x, y + 1);
                    const double left = sampleField(source, x - 1, y);
                    const double right = sampleField(source, x + 1, y);
                    value = (4.0 * px - up - down - left - right) * alpha;
                }
                if (!edgeExtraction) {
                    value += px;
                }
                destination.at(pixelIndex(x, y)) = std::clamp(value, -1.0, 2.0);
            }
        }
    };

    Field filtered {};
    Field temporary {};
    if (nBit) {
        const uint8_t mode = vh == 1 ? 1 : vh == 2 ? 2 : vh == 3 ? 3 : 0;
        applyEdge(field, filtered, mode);
    } else {
        if (vh != 0) {
            const uint8_t mode = vh == 1 ? 1 : vh == 2 ? 2 : 3;
            applyEdge(field, temporary, mode);
        } else {
            temporary = field;
        }

        const uint8_t pm = static_cast<uint8_t>((latchedRegisters_.at(0) >> 1) & 0x03);
        const bool pX = pm == 1 || pm >= 2;
        const bool pMs = pm >= 2;
        const bool mX = pm == 0;
        const bool mMs = pm >= 2;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const double px = temporary.at(pixelIndex(x, y));
                const double below = temporary.at(pixelIndex(x, std::min(y + 1, height - 1)));
                double value = 0.0;
                if (pX) {
                    value += px;
                }
                if (pMs) {
                    value += below;
                }
                if (mX) {
                    value -= px;
                }
                if (mMs) {
                    value -= below;
                }
                filtered.at(pixelIndex(x, y)) = std::clamp(value, -1.0, 2.0);
            }
        }
    }

    const double gain = gainFromRegister(reg1);
    const double vref = static_cast<double>(reg7 & 0x07) * 0.5;
    const double offset = ((sensorReg0 & 0x20) != 0 ? 1.0 : -1.0)
        * static_cast<double>(sensorReg0 & 0x1F) * 0.032;
    const uint8_t zeroPoint = static_cast<uint8_t>((sensorReg0 >> 6) & 0x03);
    const bool zeroPointClampOff = zeroPoint != 0x02;

    double darkLevel = 0.0093;
    if (!(!nBit && vh == 0)) {
        if (vh == 3) {
            darkLevel = 0.015 + 0.004 * alpha;
        } else {
            darkLevel = 0.012 + 0.004 * alpha;
        }
    }

    std::fill_n(bank.begin(), frameBytes, 0);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            double voltage = vref + offset + gain * filtered.at(pixelIndex(x, y))
                - fixedOutputShiftVolts - gain * darkLevel;
            if (zeroPointClampOff) {
                voltage -= zeroPointClampShiftVolts * gain;
            }

            const std::size_t cell = static_cast<std::size_t>(((y & 3) << 2) | (x & 3));
            const std::size_t matrixBase = 6 + cell * 3;
            const double threshold0 = thresholdScaleVolts
                * static_cast<double>(latchedRegisters_.at(matrixBase)) / 255.0;
            const double threshold1 = thresholdScaleVolts
                * static_cast<double>(latchedRegisters_.at(matrixBase + 1)) / 255.0;
            const double threshold2 = thresholdScaleVolts
                * static_cast<double>(latchedRegisters_.at(matrixBase + 2)) / 255.0;

            uint8_t color = 0;
            if (voltage < threshold0) {
                color = 3;
            } else if (voltage < threshold1) {
                color = 2;
            } else if (voltage < threshold2) {
                color = 1;
            }

            const std::size_t tile = static_cast<std::size_t>(y / 8) * 16
                + static_cast<std::size_t>(x / 8);
            const std::size_t offsetInTile = static_cast<std::size_t>(y & 7) * 2;
            const std::size_t byteOffset = tile * 16 + offsetInTile;
            const uint8_t bit = static_cast<uint8_t>(1U << (7 - (x & 7)));
            if ((color & 1) != 0) {
                bank.at(byteOffset) |= bit;
            }
            if ((color & 2) != 0) {
                bank.at(byteOffset + 1) |= bit;
            }
        }
    }
}

}  // namespace qnemu
