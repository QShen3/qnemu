/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <QObject>
#include <QString>

#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace qnemu
{

/**
 * Host-side camera source for the Game Boy Camera cartridge.
 *
 * When a system camera is available and enabled, live frames are cropped,
 * scaled to 128x112 and converted to grayscale.  Otherwise a virtual camera
 * image (or the built-in test card when no image is configured) is supplied.
 */
class SystemCamera : public QObject
{
    Q_OBJECT

public:
    static bool available();

    explicit SystemCamera(QObject* parent = nullptr);
    ~SystemCamera() override;

    void setCallback(std::function<void(const std::vector<uint8_t>&)> callback);

    /// Uses the system camera when enabled, otherwise the virtual image.
    void setEnabled(bool enabled);

    /// Path to the virtual camera image; an invalid or empty path falls back
    /// to the built-in test card.
    void setImagePath(const QString& path);

    bool isUsingSystemCamera() const { return usingSystem; }

private:
    void ensurePrivate();
    void updateSource();
    void startCamera();
    void stopCamera();
    void emitCurrentPixels();

    class Private;
    std::unique_ptr<Private> d;
    std::function<void(const std::vector<uint8_t>&)> callback;
    std::vector<uint8_t> virtualPixels;
    std::vector<uint8_t> currentPixels;
    QString imagePath;
    bool enabled = false;
    bool usingSystem = false;
};

}  // namespace qnemu
