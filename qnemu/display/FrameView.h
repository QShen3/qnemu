/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstdint>

namespace qnemu
{

/**
 * Non-owning view of a finished RGB32 frame.
 *
 * The display contract is deliberately platform-neutral: a console core can
 * present any resolution (160x144, 256x224, handheld/console native sizes)
 * without the display layer knowing which console produced it.  Pixels are
 * stored as 0xFFRRGGBB, matching FrameBuffer/QImage Format_RGB32.
 */
struct FrameView
{
    const uint32_t* pixels = nullptr;
    int width = 0;
    int height = 0;

    bool valid() const
    {
        return pixels != nullptr && width > 0 && height > 0;
    }
};

}  // namespace qnemu
