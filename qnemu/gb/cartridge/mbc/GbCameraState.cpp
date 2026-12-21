/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/gb/cartridge/mbc/GbCameraState.h"

#include <algorithm>
#include <utility>

namespace qnemu
{

CameraState::CameraState() : pixels(pixelCount, 0)
{
    // Neutral gradient placeholder so the cartridge has a usable picture even
    // before the host supplies a frame.
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int diagonal = (x * 255) / (width - 1);
            const int bands = ((x / 16 + y / 16) & 1) != 0 ? 32 : -32;
            pixels.at(static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x)) =
                static_cast<uint8_t>(std::clamp(diagonal + bands, 0, 255));
        }
    }
}

void CameraState::setImage(std::vector<uint8_t> image)
{
    if (image.size() != pixelCount) {
        return;
    }
    const std::lock_guard lock(mutex);
    pixels = std::move(image);
}

std::vector<uint8_t> CameraState::image() const
{
    const std::lock_guard lock(mutex);
    return pixels;
}

}  // namespace qnemu
