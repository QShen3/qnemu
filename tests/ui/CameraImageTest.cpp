/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#ifdef _MSC_VER
#pragma warning( push )
#pragma warning( disable:4275 )
#endif
#include <gtest/gtest.h>
#ifdef _MSC_VER
#pragma warning( pop )
#endif

#include <algorithm>
#include <cstdint>
#include <vector>

#include <QtGui/QColor>
#include <QtGui/QImage>

#include "qnemu/ui/CameraImage.h"
#include "qnemu/ui/SystemCamera.h"

namespace qnemuTest
{

TEST(CameraImageTest, DefaultPatternHasExpectedSizeAndContrast)
{
    const std::vector<uint8_t> pixels = qnemu::defaultCameraPixels();
    ASSERT_EQ(pixels.size(), qnemu::CameraImageWidth * qnemu::CameraImageHeight);
    const auto [minimum, maximum] = std::minmax_element(pixels.begin(), pixels.end());
    EXPECT_LT(*minimum, *maximum);
}

TEST(CameraImageTest, NullImageFallsBackToDefaultPattern)
{
    EXPECT_EQ(qnemu::cameraPixelsFromImage(QImage()), qnemu::defaultCameraPixels());
}

TEST(CameraImageTest, PreservesGrayscaleAtTargetSize)
{
    QImage image(qnemu::CameraImageWidth, qnemu::CameraImageHeight, QImage::Format_RGB32);
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const int value = (x * 255) / (image.width() - 1);
            image.setPixel(x, y, qRgb(value, value, value));
        }
    }

    const std::vector<uint8_t> pixels = qnemu::cameraPixelsFromImage(image);
    ASSERT_EQ(pixels.size(), qnemu::CameraImageWidth * qnemu::CameraImageHeight);
    for (int y = 0; y < qnemu::CameraImageHeight; ++y) {
        for (int x = 0; x < qnemu::CameraImageWidth; ++x) {
            const int expected = (x * 255) / (qnemu::CameraImageWidth - 1);
            EXPECT_NEAR(pixels.at(static_cast<std::size_t>(y) * qnemu::CameraImageWidth
                            + static_cast<std::size_t>(x)),
                expected, 1);
        }
    }
}

TEST(CameraImageTest, CenterCropsWiderImages)
{
    QImage image(160, 100, QImage::Format_RGB32);
    image.fill(QColor(0, 0, 0));
    // 160/100 is wider than the 128/112 target, so 114 centre columns remain.
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 23; x < 23 + 114; ++x) {
            image.setPixel(x, y, qRgb(255, 255, 255));
        }
    }

    const std::vector<uint8_t> pixels = qnemu::cameraPixelsFromImage(image);
    ASSERT_EQ(pixels.size(), qnemu::CameraImageWidth * qnemu::CameraImageHeight);
    for (const uint8_t value : pixels) {
        EXPECT_GE(value, 240);
    }
}

TEST(CameraImageTest, SystemCameraIsUnavailableWithoutGuiApplication)
{
    EXPECT_FALSE(qnemu::SystemCamera::available());
}

}  // namespace qnemuTest
