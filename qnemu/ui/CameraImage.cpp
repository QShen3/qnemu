/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/ui/CameraImage.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace qnemu
{

std::vector<uint8_t> defaultCameraPixels()
{
    std::vector<uint8_t> pixels(
        static_cast<std::size_t>(CameraImageWidth) * CameraImageHeight, 0);

    const auto setPixel = [&pixels](int x, int y, uint8_t value) {
        if (x < 0 || x >= CameraImageWidth || y < 0 || y >= CameraImageHeight) {
            return;
        }
        pixels.at(static_cast<std::size_t>(y) * CameraImageWidth
            + static_cast<std::size_t>(x)) = value;
    };
    const auto fillRect = [&setPixel](int left, int top, int right, int bottom,
                               uint8_t value) {
        for (int y = top; y <= bottom; ++y) {
            for (int x = left; x <= right; ++x) {
                setPixel(x, y, value);
            }
        }
    };

    for (int y = 0; y < CameraImageHeight; ++y) {
        for (int x = 0; x < CameraImageWidth; ++x) {
            const int gradient = 28 + (y * 64) / (CameraImageHeight - 1);
            const int checker = (((x / 16) + (y / 16)) & 1) != 0 ? 10 : -10;
            setPixel(x, y, static_cast<uint8_t>(std::clamp(gradient + checker, 0, 255)));
        }
    }

    // Simple camera silhouette test card.
    fillRect(22, 32, 105, 94, 190);
    fillRect(44, 22, 83, 33, 190);
    fillRect(94, 38, 102, 46, 255);
    for (int y = 0; y < CameraImageHeight; ++y) {
        for (int x = 0; x < CameraImageWidth; ++x) {
            const double dx = x - 64.0;
            const double dy = y - 63.0;
            const double distance = std::hypot(dx, dy);
            if (distance <= 24.0) {
                setPixel(x, y, distance <= 15.0 ? 235 : 70);
            }
            if (distance <= 7.0 && dx < 0.0 && dy < 0.0) {
                setPixel(x, y, 255);
            }
        }
    }

    return pixels;
}

std::vector<uint8_t> cameraPixelsFromImage(const QImage& source)
{
    if (source.isNull() || source.width() <= 0 || source.height() <= 0) {
        return defaultCameraPixels();
    }

    int cropX = 0;
    int cropY = 0;
    int cropWidth = source.width();
    int cropHeight = source.height();
    const qint64 sourceAspect = static_cast<qint64>(source.width()) * CameraImageHeight;
    const qint64 targetAspect = static_cast<qint64>(source.height()) * CameraImageWidth;
    if (sourceAspect > targetAspect) {
        cropWidth = std::max(1,
            source.height() * CameraImageWidth / CameraImageHeight);
        cropX = (source.width() - cropWidth) / 2;
    } else if (sourceAspect < targetAspect) {
        cropHeight = std::max(1,
            source.width() * CameraImageHeight / CameraImageWidth);
        cropY = (source.height() - cropHeight) / 2;
    }

    const QImage cropped = source.copy(cropX, cropY, cropWidth, cropHeight);
    const QImage scaled = cropped.scaled(CameraImageWidth, CameraImageHeight,
        Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    const QImage gray = scaled.convertToFormat(QImage::Format_Grayscale8);

    std::vector<uint8_t> pixels(
        static_cast<std::size_t>(CameraImageWidth) * CameraImageHeight);
    for (int y = 0; y < CameraImageHeight; ++y) {
        const uchar* line = gray.constScanLine(y);
        std::copy_n(line, CameraImageWidth,
            pixels.begin() + static_cast<std::ptrdiff_t>(y) * CameraImageWidth);
    }
    return pixels;
}

}  // namespace qnemu
