/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace qnemu
{

/// 2 KiB internal CPU work RAM mirrored through $0000-$1FFF.
class NesWorkRam
{
public:
    static constexpr std::size_t Size = 0x0800;
    static constexpr std::size_t Mask = Size - 1;

    uint8_t read(uint16_t address) const
    {
        return data.at(address & Mask);
    }

    void write(uint16_t address, uint8_t value)
    {
        data.at(address & Mask) = value;
    }

    void reset()
    {
        data.fill(0);
    }

private:
    std::array<uint8_t, Size> data {};
};

}  // namespace qnemu
