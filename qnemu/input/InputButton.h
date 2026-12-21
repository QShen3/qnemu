/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstdint>

namespace qnemu
{

/**
 * Platform-neutral host button identifier.
 *
 * The QML/host input layer only emits these logical buttons.  Each console
 * core maps the subset it actually has onto its own pad matrix (for example
 * the Game Boy joypad ignores L/R/X/Y).  Keeping the enum in the shared input
 * layer lets future consoles reuse the same key mapping and input plumbing.
 */
enum class InputButton : uint8_t
{
    right,
    left,
    up,
    down,
    a,
    b,
    select,
    start,
    l,
    r,
    x,
    y,
};

}  // namespace qnemu
