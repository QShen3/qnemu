/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstdint>
#include <memory>
#include <utility>

#include "qnemu/core/EmulationCore.h"
#include "qnemu/display/FcFrameBuffer.h"
#include "qnemu/fc/FcRegion.h"
#include "qnemu/fc/io/NesController.h"

namespace qnemu
{

class DisplayInterface;
class InputInterface;
class NesApu;
class NesCartridge;
class NesCpu;
class NesMmu;
class NesPpu;
class SoundInterface;

/**
 * One assembled FC (NES) hardware platform.
 *
 * Owns the 2A03 CPU/APU, 2C02/2C07 PPU, CPU bus and both controller ports.
 * The cartridge is shared with Fc, which swaps the mapper on load and calls
 * reset() afterwards.
 */
class FcPlatform final : public EmulationCore
{
public:
    FcPlatform(FcRegion region, std::shared_ptr<NesCartridge> cartridge,
        std::shared_ptr<DisplayInterface> display,
        SoundInterface* sound, std::shared_ptr<InputInterface> input);
    ~FcPlatform() override;

    FcPlatform(const FcPlatform&) = delete;
    FcPlatform& operator=(const FcPlatform&) = delete;

    void reset();

    void step() override;

    bool isCpuStopped() const override { return false; }
    uint64_t frameCount() const override;
    double frameRate() const override { return fcFrameRate(region_); }

    const FcFrameBuffer& frameBuffer() const;
    std::pair<int, int> frameSize() const { return {256, 240}; }

    FcRegion region() const { return region_; }

    // Diagnostics / test access.
    NesCpu& cpu() { return *cpu_; }
    NesPpu& ppu() { return *ppu_; }
    NesMmu& bus() { return *mmu_; }
    NesCartridge& cartridge() { return *cartridge_; }

private:
    FcRegion region_;
    std::shared_ptr<NesCartridge> cartridge_;
    std::shared_ptr<DisplayInterface> display_;
    std::shared_ptr<InputInterface> input_;
    SoundInterface* sound_ = nullptr;

    NesController controller1_;
    NesController controller2_;

    std::unique_ptr<NesPpu> ppu_;
    std::unique_ptr<NesApu> apu_;
    std::unique_ptr<NesMmu> mmu_;
    std::unique_ptr<NesCpu> cpu_;
};

}  // namespace qnemu
