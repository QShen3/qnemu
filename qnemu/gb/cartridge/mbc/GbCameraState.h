/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

namespace qnemu
{

/**
 * Thread-safe grayscale image shared with the Game Boy Camera cartridge.
 *
 * The host converts webcam frames or the configured virtual image to the
 * 128x112 visible sensor area.  The cartridge snapshots the image when a
 * capture starts, so a new frame arriving during exposure does not alter the
 * photo being taken.
 */
class CameraState
{
public:
    static constexpr int width = 128;
    static constexpr int height = 112;
    static constexpr std::size_t pixelCount =
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height);

    CameraState();

    /// Replaces the image; ignored unless the buffer is exactly width*height bytes.
    void setImage(std::vector<uint8_t> pixels);
    std::vector<uint8_t> image() const;

private:
    mutable std::mutex mutex;
    std::vector<uint8_t> pixels;
};

}  // namespace qnemu
