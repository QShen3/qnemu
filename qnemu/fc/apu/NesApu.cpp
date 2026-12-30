/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/fc/apu/NesApu.h"

namespace qnemu
{

void NesApu::reset()
{
    registers_.fill(0);
    channelEnabled_ = false;
    frameIrqInhibit_ = false;
}

void NesApu::step()
{
}

void NesApu::write(uint16_t address, uint8_t value)
{
    if (address >= 0x4000 && address <= 0x4013) {
        registers_[address - 0x4000] = value;
        return;
    }
    if (address == 0x4015) {
        channelEnabled_ = (value & 0x0F) != 0;
        registers_[0x15] = value;
        return;
    }
    if (address == 0x4017) {
        frameIrqInhibit_ = (value & 0x40) != 0;
        registers_[0x17] = value;
    }
}

uint8_t NesApu::readStatus() const
{
    (void)channelEnabled_;
    (void)frameIrqInhibit_;
    return 0;
}

}  // namespace qnemu
