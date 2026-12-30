/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "qnemu/display/FrameView.h"

namespace qnemu
{

/**
 * 256x240 RGB32 output frame produced by the FC (NES) 2C02 PPU.
 *
 * Pixels use the same 0xFFRRGGBB layout as FrameBuffer/SgbFrameBuffer.
 */
class FcFrameBuffer
{
public:
    static constexpr int width = 256;
    static constexpr int height = 240;
    static constexpr std::size_t pixelCount = static_cast<std::size_t>(width * height);

    uint32_t& at(int x, int y)
    {
        return pixels.at(static_cast<std::size_t>(y * width + x));
    }

    const uint32_t& at(int x, int y) const
    {
        return pixels.at(static_cast<std::size_t>(y * width + x));
    }

    void fill(uint32_t color)
    {
        pixels.fill(color);
    }

    FrameView view() const
    {
        return {pixels.data(), width, height};
    }

    std::array<uint32_t, pixelCount> pixels {};
};

}  // namespace qnemu
