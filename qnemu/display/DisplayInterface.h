/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include "qnemu/display/FrameView.h"

namespace qnemu
{

/**
 * Output side of the emulator.  A console core only pushes a finished frame
 * here; it never touches QImage or waits for the window system.  Host input
 * is a separate concern (see qnemu/input/InputInterface.h).
 */
class DisplayInterface
{
public:
    virtual ~DisplayInterface() = default;

    /// Presents a finished frame of arbitrary resolution.
    virtual void presentFrame(const FrameView& frame) = 0;

    virtual void enable() = 0;
    virtual void disable() = 0;
};

}  // namespace qnemu
