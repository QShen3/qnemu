/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstdint>

namespace qnemu
{

/**
 * CPU-side bus contract for the 2A03.
 *
 * Every read(), write() and tick() consumes exactly one CPU cycle and
 * advances the rest of the machine (3 PPU dots on NTSC, 3.2 on PAL, APU,
 * mapper clocking and OAM DMA).  While isStalled() is true the CPU idles one
 * cycle through tick() without issuing its own bus transaction.
 */
class CpuBus
{
public:
    virtual ~CpuBus() = default;

    virtual uint8_t read(uint16_t address) = 0;
    virtual void write(uint16_t address, uint8_t value) = 0;
    virtual void tick() = 0;

    virtual bool isStalled() const = 0;
    virtual bool nmiLine() const = 0;
    virtual bool irqLine() const = 0;
};

}  // namespace qnemu
