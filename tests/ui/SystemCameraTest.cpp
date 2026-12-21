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

#include <QtCore/QByteArray>
#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>
#include <QtCore/QString>

#include "qnemu/ui/CameraImage.h"
#include "qnemu/ui/SystemCamera.h"

namespace qnemuTest
{

TEST(SystemCameraTest, EmitsVirtualImageAndFallsBackToDefaultCard)
{
    qnemu::SystemCamera camera;
    std::vector<uint8_t> received;
    int calls = 0;
    camera.setCallback([&received, &calls](const std::vector<uint8_t>& pixels) {
        received = pixels;
        ++calls;
    });
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(received, qnemu::defaultCameraPixels());

    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("white.ppm"));
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    constexpr int width = 64;
    constexpr int height = 32;
    file.write(QStringLiteral("P6\n%1 %2\n255\n").arg(width).arg(height).toLatin1());
    file.write(QByteArray(width * height * 3, static_cast<char>(0xFF)));
    file.close();

    camera.setImagePath(path);
    ASSERT_EQ(received.size(), qnemu::CameraImageWidth * qnemu::CameraImageHeight);
    EXPECT_TRUE(std::all_of(received.begin(), received.end(),
        [](uint8_t value) { return value >= 250; }));
    EXPECT_GT(calls, 1);

    camera.setImagePath(directory.filePath(QStringLiteral("missing.png")));
    EXPECT_EQ(received, qnemu::defaultCameraPixels());

    camera.setEnabled(true);
    EXPECT_FALSE(camera.isUsingSystemCamera());

    camera.setImagePath(QString());
    EXPECT_EQ(received, qnemu::defaultCameraPixels());
}

}  // namespace qnemuTest
