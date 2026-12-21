/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstdint>
#include <vector>

#include <QtGui/QImage>

namespace qnemu
{

inline constexpr int CameraImageWidth = 128;
inline constexpr int CameraImageHeight = 112;

/// Center-crops the source to 8:7, scales it to 128x112 and converts it to
/// 8-bit grayscale in the Game Boy Camera's visible sensor area.
std::vector<uint8_t> cameraPixelsFromImage(const QImage& source);

/// Built-in virtual camera test card used when no image is configured.
std::vector<uint8_t> defaultCameraPixels();

}  // namespace qnemu
