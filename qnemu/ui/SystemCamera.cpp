/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/ui/SystemCamera.h"

#include <utility>

#include <QtCore/QCoreApplication>
#include <QtGui/QGuiApplication>
#include <QtGui/QImage>
#include <QtMultimedia/QCamera>
#include <QtMultimedia/QCameraDevice>
#include <QtMultimedia/QMediaCaptureSession>
#include <QtMultimedia/QMediaDevices>
#include <QtMultimedia/QVideoFrame>
#include <QtMultimedia/QVideoSink>

#include "qnemu/ui/CameraImage.h"

namespace qnemu
{

class SystemCamera::Private
{
public:
    QCamera camera;
    QMediaCaptureSession session;
    QVideoSink sink;
};

SystemCamera::SystemCamera(QObject* parent) :
    QObject(parent),
    virtualPixels(defaultCameraPixels()),
    currentPixels(virtualPixels)
{
}

SystemCamera::~SystemCamera()
{
    if (d) {
        d->camera.stop();
    }
}

void SystemCamera::ensurePrivate()
{
    if (d) {
        return;
    }
    d = std::make_unique<Private>();
    d->session.setCamera(&d->camera);
    d->session.setVideoSink(&d->sink);

    connect(&d->sink, &QVideoSink::videoFrameChanged, this,
        [this](const QVideoFrame& frame) {
            if (!enabled || !usingSystem || !frame.isValid()) {
                return;
            }
            const QImage image = frame.toImage();
            if (image.isNull()) {
                return;
            }
            currentPixels = cameraPixelsFromImage(image);
            emitCurrentPixels();
        });

    connect(&d->camera, &QCamera::errorOccurred, this,
        [this](QCamera::Error, const QString&) {
            if (!usingSystem) {
                return;
            }
            usingSystem = false;
            stopCamera();
            currentPixels = virtualPixels;
            emitCurrentPixels();
        });
}

bool SystemCamera::available()
{
    if (QCoreApplication::instance() == nullptr
        || qobject_cast<QGuiApplication*>(QCoreApplication::instance()) == nullptr) {
        return false;
    }
    return !QMediaDevices::videoInputs().isEmpty();
}

void SystemCamera::setCallback(std::function<void(const std::vector<uint8_t>&)> value)
{
    callback = std::move(value);
    emitCurrentPixels();
}

void SystemCamera::setEnabled(bool value)
{
    if (enabled == value) {
        return;
    }
    enabled = value;
    updateSource();
}

void SystemCamera::setImagePath(const QString& path)
{
    if (imagePath == path) {
        return;
    }
    imagePath = path;

    QImage image;
    if (!path.isEmpty()) {
        image.load(path);
    }
    virtualPixels = image.isNull() ? defaultCameraPixels() : cameraPixelsFromImage(image);
    if (!usingSystem) {
        currentPixels = virtualPixels;
        emitCurrentPixels();
    }
}

void SystemCamera::updateSource()
{
    const bool shouldUseSystem = enabled && available();
    if (shouldUseSystem) {
        if (!usingSystem) {
            usingSystem = true;
            startCamera();
        }
        return;
    }

    usingSystem = false;
    stopCamera();
    currentPixels = virtualPixels;
    emitCurrentPixels();
}

void SystemCamera::startCamera()
{
    QCameraDevice device = QMediaDevices::defaultVideoInput();
    if (device.isNull()) {
        const QList<QCameraDevice> devices = QMediaDevices::videoInputs();
        if (devices.isEmpty()) {
            usingSystem = false;
            currentPixels = virtualPixels;
            emitCurrentPixels();
            return;
        }
        device = devices.first();
    }
    ensurePrivate();
    d->camera.setCameraDevice(device);
    d->camera.start();
}

void SystemCamera::stopCamera()
{
    if (d) {
        d->camera.stop();
    }
}

void SystemCamera::emitCurrentPixels()
{
    if (callback) {
        callback(currentPixels);
    }
}

}  // namespace qnemu
