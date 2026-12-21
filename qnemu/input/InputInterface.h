/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstdint>
#include <functional>
#include <vector>

#include "qnemu/input/InputButton.h"

namespace qnemu
{

/**
 * Host input source.  Keeping this separate from DisplayInterface means the
 * joypad no longer needs to know about the window system (or Qt key codes),
 * and any input backend (keyboard, gamepad, replay) only has to emit
 * platform-neutral InputButton transitions plus the optional device channels
 * below.  Cores ignore buttons they do not have.
 */
class InputInterface
{
public:
    virtual ~InputInterface() = default;

    virtual void setButtonPressCallback(std::function<void(InputButton)> callback) = 0;
    virtual void setButtonReleaseCallback(std::function<void(InputButton)> callback) = 0;

    /// Normalized accelerometer input in g units (X left, Y up).
    virtual void setAccelerometerCallback(std::function<void(float, float)> /*callback*/) {}

    /// 128x112 grayscale camera frame for the Game Boy Camera cartridge.
    virtual void setCameraCallback(std::function<void(const std::vector<uint8_t>&)> /*callback*/) {}
};

}  // namespace qnemu
