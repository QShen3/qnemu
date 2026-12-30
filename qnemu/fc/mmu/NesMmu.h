/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstdint>

#include "qnemu/fc/FcRegion.h"
#include "qnemu/fc/cpu/CpuBus.h"
#include "qnemu/fc/memory/NesWorkRam.h"

namespace qnemu
{

class NesApu;
class NesCartridge;
class NesController;
class NesPpu;

/**
 * CPU address space and system timing for the Family Computer.
 *
 * $0000-$1FFF  2 KiB work RAM (mirrored)
 * $2000-$3FFF  PPU registers (mirrored every 8 bytes)
 * $4000-$4017  APU, OAM DMA ($4014) and controller strobe / ports
 * $4018-$5FFF  open bus
 * $6000-$7FFF  cartridge PRG-RAM
 * $8000-$FFFF  cartridge PRG-ROM through the mapper
 *
 * One CPU cycle equals 3 PPU dots on NTSC and 3.2 (16/5) on PAL.  OAM DMA
 * stalls the CPU for 513 or 514 cycles and copies 256 bytes to $2004.
 */
class NesMmu final : public CpuBus
{
public:
    NesMmu(NesPpu& ppu, NesApu& apu, NesCartridge& cartridge,
        NesController& controller1, NesController& controller2, FcRegion region);

    void reset();
    void setRegion(FcRegion region);

    uint8_t read(uint16_t address) override;
    void write(uint16_t address, uint8_t value) override;
    void tick() override;

    bool isStalled() const override { return dmaActive_; }
    bool nmiLine() const override;
    bool irqLine() const override;

    uint64_t cpuCycles() const { return cycles_; }
    uint8_t openBus() const { return openBus_; }
    bool dmaActive() const { return dmaActive_; }
    int dmaCyclesRemaining() const { return dmaTotal_ - dmaElapsed_; }

private:
    uint8_t readBus(uint16_t address);
    void writeBus(uint16_t address, uint8_t value);
    void stepHardwareCycle();
    void beginDma(uint8_t page);
    void advanceDma();

    NesPpu& ppu_;
    NesApu& apu_;
    NesCartridge& cartridge_;
    NesController& controller1_;
    NesController& controller2_;
    NesWorkRam workRam_;
    FcRegion region_;

    uint8_t openBus_ = 0;
    uint64_t cycles_ = 0;
    int palDotsAccumulator_ = 0;

    bool dmaActive_ = false;
    uint8_t dmaPage_ = 0;
    int dmaTotal_ = 0;
    int dmaElapsed_ = 0;
    uint8_t dmaLatch_ = 0;
};

}  // namespace qnemu
