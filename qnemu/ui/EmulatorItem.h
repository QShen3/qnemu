/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <atomic>
#include <functional>
#include <mutex>
#include <optional>
#include <vector>

#include <QtCore/QHash>
#include <QtCore/QObject>
#include <QtCore/QSet>
#include <QtCore/QString>
#include <QtCore/QVariantMap>
#include <QtGui/QFocusEvent>
#include <QtGui/QImage>
#include <QtGui/QKeyEvent>
#include <QtQuick/QQuickPaintedItem>

#include "qnemu/display/DisplayInterface.h"
#include "qnemu/input/InputButton.h"
#include "qnemu/input/InputInterface.h"
#include "qnemu/ui/SystemAccelerometer.h"
#include "qnemu/ui/SystemCamera.h"

namespace qnemu
{

/**
 * QML view of the emulator framebuffer.
 *
 * The console core calls presentFrame() from the emulation thread.  The
 * latest frame is copied under a mutex and a queued signal asks the GUI
 * thread to schedule a repaint.  Input events are translated to
 * platform-neutral InputButton transitions and forwarded through
 * InputInterface.
 */
class EmulatorItem : public QQuickPaintedItem, public DisplayInterface, public InputInterface
{
    Q_OBJECT
    Q_PROPERTY(int frameWidth READ frameWidth NOTIFY frameReady)
    Q_PROPERTY(int frameHeight READ frameHeight NOTIFY frameReady)
public:
    explicit EmulatorItem(QQuickItem* parent = nullptr);
    ~EmulatorItem() override = default;

    void presentFrame(const FrameView& frame) override;
    void enable() override;
    void disable() override;

    void setButtonPressCallback(std::function<void(InputButton)> callback) override;
    void setButtonReleaseCallback(std::function<void(InputButton)> callback) override;
    void setAccelerometerCallback(std::function<void(float, float)> callback) override;
    void setCameraCallback(std::function<void(const std::vector<uint8_t>&)> callback) override;

    /// Replaces the host-key to Game Boy button mapping.
    void setKeyBindings(const QVariantMap& bindings);

    /// Uses the host sensor when available; keyboard tilt is the fallback.
    void setSystemAccelerometerEnabled(bool enabled);

    /// Applies camera source settings; the camera only runs while a Game Boy
    /// Camera cartridge is active.
    void setCameraSettings(bool useSystemCamera, const QString& virtualImagePath);
    void setCameraActive(bool active);

    /// Releases every key currently held in this view (window deactivation).
    Q_INVOKABLE void releaseAllButtons();

    /// Presses or releases a virtual gamepad button ("up", "down", "left",
    /// "right", "a", "b", "select", "start").  Used by the touch overlay.
    Q_INVOKABLE void pressVirtualButton(const QString& name);
    Q_INVOKABLE void releaseVirtualButton(const QString& name);

    /// Returns a copy of the latest presented frame (thread-safe).
    QImage snapshot() const;

    int frameWidth() const;
    int frameHeight() const;

signals:
    void frameReady();

protected:
    void paint(QPainter* painter) override;

    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;

private:
    void presentPixels(const uint32_t* pixels, int width, int height);
    std::optional<InputButton> buttonForQtKey(int key) const;
    int tiltForQtKey(int key) const;
    void updateKeyboardTilt();
    void emitAccelerometer(float x, float y);

    mutable std::mutex frameMutex;
    QImage frameImage;
    bool hasFrame = false;
    std::atomic_bool enabled {true};
    std::atomic_bool updatePending {false};
    QHash<int, InputButton> keyBindings;
    QSet<int> pressedKeys;
    QHash<int, int> tiltBindings;
    QSet<int> pressedTiltKeys;
    QHash<QString, InputButton> pressedVirtualButtons;
    bool systemAccelerometerEnabled_ = false;
    SystemAccelerometer systemAccelerometer_;
    SystemCamera systemCamera_;
    bool cameraActive_ = false;
    bool useSystemCamera_ = false;

    std::function<void(InputButton)> buttonPressCallback;
    std::function<void(InputButton)> buttonReleaseCallback;
    std::function<void(float, float)> accelerometerCallback;
    std::function<void(const std::vector<uint8_t>&)> cameraCallback;
};

}  // namespace qnemu
