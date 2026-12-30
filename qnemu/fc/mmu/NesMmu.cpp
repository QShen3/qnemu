/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/fc/mmu/NesMmu.h"

#include "qnemu/fc/apu/NesApu.h"
#include "qnemu/fc/cartridge/NesCartridge.h"
#include "qnemu/fc/io/NesController.h"
#include "qnemu/fc/ppu/NesPpu.h"

namespace qnemu
{

NesMmu::NesMmu(NesPpu& ppu, NesApu& apu, NesCartridge& cartridge,
    NesController& controller1, NesController& controller2, FcRegion region) :
    ppu_(ppu),
    apu_(apu),
    cartridge_(cartridge),
    controller1_(controller1),
    controller2_(controller2),
    region_(region)
{
}

void NesMmu::reset()
{
    workRam_.reset();
    controller1_.reset();
    controller2_.reset();
    openBus_ = 0;
    cycles_ = 0;
    palDotsAccumulator_ = 0;
    dmaActive_ = false;
    dmaPage_ = 0;
    dmaTotal_ = 0;
    dmaElapsed_ = 0;
    dmaLatch_ = 0;
    ppu_.setRegion(region_);
    ppu_.reset();
    apu_.reset();
    cartridge_.reset();
}

void NesMmu::setRegion(FcRegion region)
{
    region_ = region;
    ppu_.setRegion(region);
}

uint8_t NesMmu::read(uint16_t address)
{
    stepHardwareCycle();
    const uint8_t value = readBus(address);
    openBus_ = value;
    return value;
}

void NesMmu::write(uint16_t address, uint8_t value)
{
    stepHardwareCycle();
    writeBus(address, value);
    openBus_ = value;
}

void NesMmu::tick()
{
    stepHardwareCycle();
}

bool NesMmu::nmiLine() const
{
    return ppu_.nmiLine();
}

bool NesMmu::irqLine() const
{
    return apu_.irqLine() || cartridge_.irqLine();
}

uint8_t NesMmu::readBus(uint16_t address)
{
    if (address < 0x2000) {
        return workRam_.read(address);
    }
    if (address < 0x4000) {
        return ppu_.readRegister(static_cast<uint16_t>(address & 0x07U));
    }
    if (address < 0x4020) {
        if (address == 0x4015) {
            return apu_.readStatus();
        }
        if (address == 0x4016) {
            return static_cast<uint8_t>((openBus_ & 0xFEU)
                | (controller1_.read() & 0x01U));
        }
        if (address == 0x4017) {
            return static_cast<uint8_t>((openBus_ & 0xFEU)
                | (controller2_.read() & 0x01U));
        }
        // Write-only APU registers and $4018-$401F return open bus.
        return openBus_;
    }
    if (address < 0x6000) {
        return openBus_;
    }
    if (!cartridge_.loaded()) {
        return openBus_;
    }
    return cartridge_.prgRead(address);
}

void NesMmu::writeBus(uint16_t address, uint8_t value)
{
    if (address < 0x2000) {
        workRam_.write(address, value);
        return;
    }
    if (address < 0x4000) {
        ppu_.writeRegister(static_cast<uint16_t>(address & 0x07U), value);
        return;
    }
    if (address < 0x4020) {
        if (address == 0x4014) {
            beginDma(value);
        } else if (address == 0x4016) {
            controller1_.writeStrobe(value);
            controller2_.writeStrobe(value);
        } else if (address == 0x4015 || address == 0x4017
            || (address >= 0x4000 && address <= 0x4013)) {
            apu_.write(address, value);
        }
        return;
    }
    if (address >= 0x6000 && cartridge_.loaded()) {
        cartridge_.prgWrite(address, value);
    }
}

void NesMmu::stepHardwareCycle()
{
    if (region_ == FcRegion::pal) {
        palDotsAccumulator_ += 16;
        const int dots = palDotsAccumulator_ / 5;
        palDotsAccumulator_ %= 5;
        ppu_.stepDots(dots);
    } else {
        ppu_.stepDots(3);
    }
    apu_.step();
    cartridge_.cpuCycle();
    ++cycles_;
    if (dmaActive_) {
        advanceDma();
    }
}

void NesMmu::beginDma(uint8_t page)
{
    dmaPage_ = page;
    dmaActive_ = true;
    dmaElapsed_ = 0;
    dmaLatch_ = 0;
    // One halt cycle, plus one alignment cycle when starting on an odd cycle,
    // followed by 256 read / write pairs = 513 or 514 CPU cycles.
    dmaTotal_ = 513 + static_cast<int>(cycles_ & 0x01U);
}

void NesMmu::advanceDma()
{
    ++dmaElapsed_;
    const int alignment = dmaTotal_ - 513;
    const int dataStart = 1 + alignment;
    if (dmaElapsed_ > dataStart) {
        const int index = dmaElapsed_ - dataStart - 1;
        if ((index & 1) == 0) {
            const uint16_t source = static_cast<uint16_t>(
                (static_cast<uint16_t>(dmaPage_) << 8) | ((index >> 1) & 0xFF));
            dmaLatch_ = readBus(source);
        } else {
            writeBus(0x2004, dmaLatch_);
        }
    }
    if (dmaElapsed_ >= dmaTotal_) {
        dmaActive_ = false;
    }
}

}  // namespace qnemu
