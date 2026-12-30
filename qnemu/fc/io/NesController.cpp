/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/fc/io/NesController.h"

namespace qnemu
{

namespace
{

uint8_t maskForButton(InputButton button)
{
    switch (button) {
    case InputButton::a:
        return 0x01;
    case InputButton::b:
        return 0x02;
    case InputButton::select:
        return 0x04;
    case InputButton::start:
        return 0x08;
    case InputButton::up:
        return 0x10;
    case InputButton::down:
        return 0x20;
    case InputButton::left:
        return 0x40;
    case InputButton::right:
        return 0x80;
    case InputButton::l:
    case InputButton::r:
    case InputButton::x:
    case InputButton::y:
        return 0x00;
    }
    return 0x00;
}

}  // namespace

void NesController::reset()
{
    const std::lock_guard lock(mutex);
    buttons = 0;
    readIndex = 0;
    strobe = false;
}

void NesController::setButtonState(InputButton button, bool pressed)
{
    const uint8_t mask = maskForButton(button);
    if (mask == 0) {
        return;
    }
    const std::lock_guard lock(mutex);
    if (pressed) {
        buttons = static_cast<uint8_t>(buttons | mask);
    } else {
        buttons = static_cast<uint8_t>(buttons & ~mask);
    }
}

void NesController::writeStrobe(uint8_t value)
{
    const std::lock_guard lock(mutex);
    strobe = (value & 0x01) != 0;
    if (strobe) {
        readIndex = 0;
    }
}

uint8_t NesController::read()
{
    const std::lock_guard lock(mutex);
    if (strobe) {
        return static_cast<uint8_t>(buttons & 0x01);
    }
    if (readIndex < 8) {
        const uint8_t bit = static_cast<uint8_t>((buttons >> readIndex) & 0x01);
        ++readIndex;
        return bit;
    }
    return 1;
}

}  // namespace qnemu
