/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstdint>
#include <mutex>

#include "qnemu/input/InputButton.h"

namespace qnemu
{

/**
 * Standard NES / Famicom serial controller port ($4016 / $4017).
 *
 * Writing bit 0 of $4016 latches the button state while the strobe is high.
 * With the strobe low, each read returns the next button bit in the order
 * A, B, Select, Start, Up, Down, Left, Right.  Reads after the eighth return
 * 1 on standard controllers.  The upper seven data bus bits are supplied by
 * the bus via open bus, not by this class.
 */
class NesController
{
public:
    NesController() = default;

    void reset();

    /// Called by the host input backend.  Safe to call from another thread.
    void setButtonState(InputButton button, bool pressed);

    void writeStrobe(uint8_t value);
    uint8_t read();

private:
    mutable std::mutex mutex;
    uint8_t buttons = 0;
    uint8_t readIndex = 0;
    bool strobe = false;
};

}  // namespace qnemu
