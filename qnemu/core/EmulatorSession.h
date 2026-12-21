/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <utility>

namespace qnemu
{

/**
 * Host-facing handle to one running emulated system.
 *
 * AppController only talks to this interface for pause, audio and frame
 * dimensions; loading, platform selection and link wiring belong to the
 * console-specific SessionHost implementation.
 */
class EmulatorSession
{
public:
    virtual ~EmulatorSession() = default;

    virtual void setPaused(bool paused) = 0;
    virtual bool isPaused() const = 0;
    virtual void setSoundEnabled(bool enabled) = 0;
    virtual void stop() = 0;

    /// Native output size used to resize the host game window.
    virtual std::pair<int, int> frameSize() const = 0;
};

}  // namespace qnemu
