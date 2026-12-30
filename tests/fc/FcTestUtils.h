/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstdint>
#include <functional>
#include <vector>

#include "qnemu/display/DisplayInterface.h"
#include "qnemu/input/InputInterface.h"

namespace qnemuTest
{

/// Builds a valid iNES image with the requested PRG / CHR bank counts.
inline std::vector<uint8_t> makeNromImage(uint8_t prgBanks = 1,
    uint8_t chrBanks = 0, uint8_t flags6 = 0, uint8_t flags7 = 0)
{
    std::vector<uint8_t> image(16
            + static_cast<std::size_t>(prgBanks) * 16 * 1024
            + static_cast<std::size_t>(chrBanks) * 8 * 1024,
        0);
    image[0] = 0x4E;
    image[1] = 0x45;
    image[2] = 0x53;
    image[3] = 0x1A;
    image[4] = prgBanks;
    image[5] = chrBanks;
    image[6] = flags6;
    image[7] = flags7;
    return image;
}

class FakeDisplay final : public qnemu::DisplayInterface
{
public:
    void presentFrame(const qnemu::FrameView& frame) override
    {
        ++presentedFrames;
        lastWidth = frame.width;
        lastHeight = frame.height;
        if (frame.valid()) {
            pixels.assign(frame.pixels,
                frame.pixels + static_cast<std::size_t>(frame.width * frame.height));
        }
    }

    void enable() override { ++enables; }
    void disable() override { ++disables; }

    int presentedFrames = 0;
    int lastWidth = 0;
    int lastHeight = 0;
    int enables = 0;
    int disables = 0;
    std::vector<uint32_t> pixels;
};

class FakeInput final : public qnemu::InputInterface
{
public:
    void setButtonPressCallback(std::function<void(qnemu::InputButton)> callback) override
    {
        pressCallback = std::move(callback);
    }

    void setButtonReleaseCallback(std::function<void(qnemu::InputButton)> callback) override
    {
        releaseCallback = std::move(callback);
    }

    void press(qnemu::InputButton button) const
    {
        if (pressCallback) {
            pressCallback(button);
        }
    }

    void release(qnemu::InputButton button) const
    {
        if (releaseCallback) {
            releaseCallback(button);
        }
    }

private:
    std::function<void(qnemu::InputButton)> pressCallback;
    std::function<void(qnemu::InputButton)> releaseCallback;
};

}  // namespace qnemuTest
