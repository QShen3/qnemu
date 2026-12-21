/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstdint>

namespace qnemu
{

/**
 * Timing-facing contract implemented by every console core.
 *
 * The host emulation loop only owns the thread, pause/resume and frame
 * pacing.  Hardware-specific stepping and STOP/display state stay behind
 * this small interface, so future consoles can reuse the loop unchanged.
 */
class EmulationCore
{
public:
    virtual ~EmulationCore() = default;

    /// Advances the machine by one scheduler or CPU step.
    virtual void step() = 0;

    /// True while the CPU/console is stopped and the display should blank.
    virtual bool isCpuStopped() const = 0;

    /// Monotonic counter incremented whenever a complete frame is ready.
    virtual uint64_t frameCount() const = 0;

    /// Native frame rate used by the host loop to pace emulation.
    virtual double frameRate() const = 0;
};

}  // namespace qnemu
