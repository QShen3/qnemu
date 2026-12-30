/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/fc/ppu/NesPpu.h"

#include <algorithm>
#include <cstddef>

#include "qnemu/display/DisplayInterface.h"
#include "qnemu/fc/cartridge/NesCartridge.h"
#include "qnemu/fc/ppu/NesPalette.h"

namespace qnemu
{

namespace
{

uint8_t reverseBits(uint8_t value)
{
    value = static_cast<uint8_t>((value & 0xF0U) >> 4 | (value & 0x0FU) << 4);
    value = static_cast<uint8_t>((value & 0xCCU) >> 2 | (value & 0x33U) << 2);
    value = static_cast<uint8_t>((value & 0xAAU) >> 1 | (value & 0x55U) << 1);
    return value;
}

}  // namespace

NesPpu::NesPpu(std::shared_ptr<DisplayInterface> display, NesCartridge& cartridge) :
    display_(display.get()),
    cartridge_(cartridge)
{
    reset();
}

void NesPpu::reset()
{
    ctrl_ = 0;
    mask_ = 0;
    oamAddr_ = 0;
    vblank_ = false;
    sprite0Hit_ = false;
    spriteOverflow_ = false;
    ioData_ = 0;
    readBuffer_ = 0;

    v_ = 0;
    t_ = 0;
    fineX_ = 0;
    w_ = false;

    scanline_ = 0;
    dot_ = 0;
    frameOdd_ = false;
    frameCount_ = 0;

    palette_.fill(0);
    oam_.fill(0);

    nextTileId_ = 0;
    nextTileAttr_ = 0;
    nextTileLow_ = 0;
    nextTileHigh_ = 0;
    bgShiftLow_ = 0;
    bgShiftHigh_ = 0;
    bgAttrLow_ = 0;
    bgAttrHigh_ = 0;

    sprites_.fill(Sprite {});
    secondaryOam_.fill(0xFF);
    secondaryIndex_.fill(0xFF);
    secondaryCount_ = 0;
    evalM_ = 0;
    evalN_ = 0;
    evalByte_ = 0;
    evalCopying_ = false;
    evalValue_ = 0;

    frameBuffer_.fill(0xFF000000U);
}

void NesPpu::stepDots(int dots)
{
    for (int index = 0; index < dots; ++index) {
        stepDot();
    }
}

void NesPpu::stepDot()
{
    const int preRenderLine = region_ == FcRegion::pal ? 311 : 261;
    const bool rendering = (mask_ & 0x18U) != 0;
    const bool renderLine = scanline_ < 240 || scanline_ == preRenderLine;

    if (scanline_ == 241 && dot_ == 1) {
        vblank_ = true;
    }
    if (scanline_ == preRenderLine && dot_ == 1) {
        vblank_ = false;
        sprite0Hit_ = false;
        spriteOverflow_ = false;
    }

    if (renderLine) {
        if (scanline_ < 240 && dot_ >= 1 && dot_ <= 256) {
            const int x = dot_ - 1;
            if (rendering) {
                renderPixel(x);
            } else {
                renderBackdropPixel(x);
            }
        }

        if (rendering) {
            const bool activeFetch = (dot_ >= 1 && dot_ <= 256)
                || (dot_ >= 321 && dot_ <= 336);
            if (activeFetch) {
                shiftBackground();
                const int phase = (dot_ - 1) & 7;
                switch (phase) {
                case 0:
                    fetchNametable();
                    break;
                case 2:
                    fetchAttribute();
                    break;
                case 4:
                    fetchPatternLow();
                    break;
                case 6:
                    fetchPatternHigh();
                    break;
                case 7:
                    loadBackgroundShifters();
                    incrementCoarseX();
                    break;
                default:
                    break;
                }
                if (dot_ == 256) {
                    incrementY();
                }
            }

            if (dot_ == 257) {
                copyHorizontal();
                secondaryCount_ = evalN_;
            }
            if (dot_ >= 257 && dot_ <= 320 && scanline_ < 240) {
                const int slot = (dot_ - 257) / 8;
                const int phase = (dot_ - 257) % 8;
                if (phase == 0) {
                    fetchSpriteSlot(slot);
                }
            }
            if (scanline_ == preRenderLine && dot_ >= 280 && dot_ <= 304) {
                copyVertical();
            }
            if (scanline_ < 240) {
                if (dot_ == 1) {
                    beginSpriteEvaluation();
                } else if (dot_ >= 65 && dot_ <= 256) {
                    spriteEvaluationDot(dot_);
                }
            }
        }
    }

    const int lineCount = region_ == FcRegion::pal ? 312 : 262;
    if (scanline_ == preRenderLine && dot_ == 339 && region_ == FcRegion::ntsc
        && rendering && frameOdd_) {
        // Odd NTSC frames skip the last dot of the pre-render line.
        scanline_ = 0;
        dot_ = 0;
        frameOdd_ = !frameOdd_;
        return;
    }

    if (dot_ == 340) {
        dot_ = 0;
        if (scanline_ == 239) {
            ++frameCount_;
            if (display_ != nullptr) {
                display_->presentFrame(frameBuffer_.view());
            }
        }
        if (scanline_ + 1 >= lineCount) {
            scanline_ = 0;
            frameOdd_ = !frameOdd_;
        } else {
            ++scanline_;
        }
    } else {
        ++dot_;
    }
}

uint8_t NesPpu::readRegister(uint16_t address)
{
    switch (address & 0x07U) {
    case 0:
    case 1:
    case 3:
    case 5:
    case 6:
        return ioData_;
    case 2: {
        const uint8_t value = static_cast<uint8_t>(
            (vblank_ ? 0x80U : 0x00U) | (sprite0Hit_ ? 0x40U : 0x00U)
            | (spriteOverflow_ ? 0x20U : 0x00U) | (ioData_ & 0x1FU));
        vblank_ = false;
        w_ = false;
        ioData_ = value;
        return value;
    }
    case 4: {
        uint8_t value = oam_[oamAddr_];
        if ((oamAddr_ & 0x03U) == 0x02U) {
            value = static_cast<uint8_t>(value & 0xE3U);
        }
        ioData_ = value;
        return value;
    }
    case 7:
    default: {
        const uint16_t address14 = static_cast<uint16_t>(v_ & 0x3FFFU);
        uint8_t value = 0;
        if (address14 >= 0x3F00U) {
            cartridge_.ppuAddress(address14);
            const uint8_t palette = paletteRead(static_cast<uint8_t>(address14 & 0x1FU));
            value = static_cast<uint8_t>((ioData_ & 0xC0U) | (palette & 0x3FU));
            readBuffer_ = readPpuMemory(static_cast<uint16_t>(address14 & 0x2FFFU));
        } else {
            value = readBuffer_;
            readBuffer_ = readPpuMemory(address14);
        }
        v_ = static_cast<uint16_t>((v_ + ((ctrl_ & 0x04U) != 0 ? 32U : 1U)) & 0x7FFFU);
        ioData_ = value;
        return value;
    }
    }
}

void NesPpu::writeRegister(uint16_t address, uint8_t value)
{
    switch (address & 0x07U) {
    case 0:
        ctrl_ = value;
        t_ = static_cast<uint16_t>((t_ & 0xF3FFU)
            | (static_cast<uint16_t>(value & 0x03U) << 10));
        ioData_ = value;
        break;
    case 1:
        mask_ = value;
        ioData_ = value;
        break;
    case 2:
        break;
    case 3:
        oamAddr_ = value;
        ioData_ = value;
        break;
    case 4:
        oam_[oamAddr_] = value;
        ++oamAddr_;
        ioData_ = value;
        break;
    case 5:
        if (!w_) {
            t_ = static_cast<uint16_t>((t_ & ~0x001FU) | (value >> 3));
            fineX_ = static_cast<uint8_t>(value & 0x07U);
            w_ = true;
        } else {
            t_ = static_cast<uint16_t>((t_ & ~0x73E0U)
                | (static_cast<uint16_t>(value & 0x07U) << 12)
                | (static_cast<uint16_t>(value & 0xF8U) << 2));
            w_ = false;
        }
        ioData_ = value;
        break;
    case 6:
        if (!w_) {
            t_ = static_cast<uint16_t>((t_ & 0x00FFU)
                | (static_cast<uint16_t>(value & 0x3FU) << 8));
            w_ = true;
        } else {
            t_ = static_cast<uint16_t>((t_ & 0x7F00U) | value);
            v_ = t_;
            w_ = false;
        }
        ioData_ = value;
        break;
    case 7:
    default: {
        const uint16_t address14 = static_cast<uint16_t>(v_ & 0x3FFFU);
        if (address14 >= 0x3F00U) {
            cartridge_.ppuAddress(address14);
            paletteWrite(static_cast<uint8_t>(address14 & 0x1FU),
                static_cast<uint8_t>(value & 0x3FU));
        } else {
            writePpuMemory(address14, value);
        }
        v_ = static_cast<uint16_t>((v_ + ((ctrl_ & 0x04U) != 0 ? 32U : 1U)) & 0x7FFFU);
        ioData_ = value;
        break;
    }
    }
}

uint8_t NesPpu::readPpuMemory(uint16_t address)
{
    address = static_cast<uint16_t>(address & 0x3FFFU);
    cartridge_.ppuAddress(address);
    if (address < 0x2000U) {
        return cartridge_.chrRead(address);
    }
    if (address < 0x3F00U) {
        return cartridge_.nametableRead(static_cast<uint16_t>(address & 0x2FFFU));
    }
    return paletteRead(static_cast<uint8_t>(address & 0x1FU));
}

void NesPpu::writePpuMemory(uint16_t address, uint8_t value)
{
    address = static_cast<uint16_t>(address & 0x3FFFU);
    cartridge_.ppuAddress(address);
    if (address < 0x2000U) {
        cartridge_.chrWrite(address, value);
    } else if (address < 0x3F00U) {
        cartridge_.nametableWrite(static_cast<uint16_t>(address & 0x2FFFU), value);
    } else {
        paletteWrite(static_cast<uint8_t>(address & 0x1FU), value);
    }
}

uint8_t NesPpu::paletteRead(uint8_t address) const
{
    uint8_t index = static_cast<uint8_t>(address & 0x1FU);
    if ((index & 0x13U) == 0x10U) {
        index = static_cast<uint8_t>(index & ~0x10U);
    }
    return static_cast<uint8_t>(palette_[index] & 0x3FU);
}

void NesPpu::paletteWrite(uint8_t address, uint8_t value)
{
    uint8_t index = static_cast<uint8_t>(address & 0x1FU);
    if ((index & 0x13U) == 0x10U) {
        index = static_cast<uint8_t>(index & ~0x10U);
    }
    palette_[index] = static_cast<uint8_t>(value & 0x3FU);
}

void NesPpu::shiftBackground()
{
    bgShiftLow_ = static_cast<uint16_t>(bgShiftLow_ << 1);
    bgShiftHigh_ = static_cast<uint16_t>(bgShiftHigh_ << 1);
    bgAttrLow_ = static_cast<uint16_t>(bgAttrLow_ << 1);
    bgAttrHigh_ = static_cast<uint16_t>(bgAttrHigh_ << 1);
}

void NesPpu::fetchNametable()
{
    nextTileId_ = readPpuMemory(static_cast<uint16_t>(0x2000U | (v_ & 0x0FFFU)));
}

void NesPpu::fetchAttribute()
{
    const uint16_t address = static_cast<uint16_t>(0x23C0U | (v_ & 0x0C00U)
        | ((v_ >> 4) & 0x0038U) | ((v_ >> 2) & 0x0007U));
    uint8_t attribute = readPpuMemory(address);
    if ((v_ & 0x0040U) != 0) {
        attribute = static_cast<uint8_t>(attribute >> 4);
    }
    if ((v_ & 0x0002U) != 0) {
        attribute = static_cast<uint8_t>(attribute >> 2);
    }
    nextTileAttr_ = static_cast<uint8_t>(attribute & 0x03U);
}

void NesPpu::fetchPatternLow()
{
    const uint16_t base = (ctrl_ & 0x10U) != 0 ? 0x1000U : 0x0000U;
    const uint16_t address = static_cast<uint16_t>(base
        | (static_cast<uint16_t>(nextTileId_) << 4)
        | ((v_ >> 12) & 0x0007U));
    nextTileLow_ = readPpuMemory(address);
}

void NesPpu::fetchPatternHigh()
{
    const uint16_t base = (ctrl_ & 0x10U) != 0 ? 0x1000U : 0x0000U;
    const uint16_t address = static_cast<uint16_t>(base
        | (static_cast<uint16_t>(nextTileId_) << 4)
        | 0x0008U | ((v_ >> 12) & 0x0007U));
    nextTileHigh_ = readPpuMemory(address);
}

void NesPpu::loadBackgroundShifters()
{
    bgShiftLow_ = static_cast<uint16_t>((bgShiftLow_ & 0xFF00U) | nextTileLow_);
    bgShiftHigh_ = static_cast<uint16_t>((bgShiftHigh_ & 0xFF00U) | nextTileHigh_);
    bgAttrLow_ = static_cast<uint16_t>((bgAttrLow_ & 0xFF00U)
        | ((nextTileAttr_ & 0x01U) != 0 ? 0xFFU : 0x00U));
    bgAttrHigh_ = static_cast<uint16_t>((bgAttrHigh_ & 0xFF00U)
        | ((nextTileAttr_ & 0x02U) != 0 ? 0xFFU : 0x00U));
}

void NesPpu::incrementCoarseX()
{
    if ((v_ & 0x001FU) == 31U) {
        v_ = static_cast<uint16_t>(v_ & ~0x001FU);
        v_ = static_cast<uint16_t>(v_ ^ 0x0400U);
    } else {
        v_ = static_cast<uint16_t>(v_ + 1U);
    }
}

void NesPpu::incrementY()
{
    if ((v_ & 0x7000U) != 0x7000U) {
        v_ = static_cast<uint16_t>(v_ + 0x1000U);
        return;
    }
    v_ = static_cast<uint16_t>(v_ & ~0x7000U);
    int coarseY = (v_ & 0x03E0U) >> 5;
    if (coarseY == 29) {
        coarseY = 0;
        v_ = static_cast<uint16_t>(v_ ^ 0x0800U);
    } else if (coarseY == 31) {
        coarseY = 0;
    } else {
        ++coarseY;
    }
    v_ = static_cast<uint16_t>((v_ & ~0x03E0U) | (static_cast<uint16_t>(coarseY) << 5));
}

void NesPpu::copyHorizontal()
{
    v_ = static_cast<uint16_t>((v_ & ~0x041FU) | (t_ & 0x041FU));
}

void NesPpu::copyVertical()
{
    v_ = static_cast<uint16_t>((v_ & ~0x7BE0U) | (t_ & 0x7BE0U));
}

void NesPpu::renderPixel(int x)
{
    const bool showBackground = (mask_ & 0x08U) != 0;
    const bool showSprites = (mask_ & 0x10U) != 0;
    const bool backgroundLeft = (mask_ & 0x02U) != 0;
    const bool spriteLeft = (mask_ & 0x04U) != 0;
    const bool backgroundVisible = showBackground && (x >= 8 || backgroundLeft);
    const bool spritesVisible = showSprites && (x >= 8 || spriteLeft);

    int backgroundPixel = 0;
    int backgroundPalette = 0;
    if (backgroundVisible) {
        const int bit0 = (bgShiftLow_ >> 15) & 1;
        const int bit1 = (bgShiftHigh_ >> 15) & 1;
        backgroundPixel = bit0 | (bit1 << 1);
        backgroundPalette = ((bgAttrLow_ >> 15) & 1)
            | (((bgAttrHigh_ >> 15) & 1) << 1);
    }

    int spritePixel = 0;
    int spritePalette = 0;
    bool spriteBehindBackground = false;
    bool sprite0Opaque = false;

    for (int slot = 0; slot < 8; ++slot) {
        const Sprite& sprite = sprites_[static_cast<std::size_t>(slot)];
        if (!sprite.active) {
            continue;
        }
        const int offset = x - static_cast<int>(sprite.x);
        if (offset < 0 || offset >= 8) {
            continue;
        }
        const int bit = 7 - offset;
        const int pixel = ((sprite.low >> bit) & 1)
            | (((sprite.high >> bit) & 1) << 1);
        if (pixel == 0) {
            continue;
        }
        if (slot == 0 && sprite.isSprite0 && spritesVisible) {
            sprite0Opaque = true;
        }
        if (!spritesVisible) {
            continue;
        }
        if (spritePixel == 0) {
            spritePixel = pixel;
            spritePalette = sprite.attr & 0x03;
            spriteBehindBackground = (sprite.attr & 0x20U) != 0;
        }
    }

    if (sprite0Opaque && backgroundPixel != 0 && x != 255) {
        sprite0Hit_ = true;
    }

    int paletteIndex = 0;
    if (spritePixel != 0 && (backgroundPixel == 0 || !spriteBehindBackground)) {
        paletteIndex = 0x10 | (spritePalette << 2) | spritePixel;
    } else if (backgroundPixel != 0) {
        paletteIndex = (backgroundPalette << 2) | backgroundPixel;
    }
    const uint8_t color = paletteRead(static_cast<uint8_t>(paletteIndex));
    frameBuffer_.at(x, scanline_) = nesRenderColor(color, region_,
        (mask_ & 0x01U) != 0, static_cast<uint8_t>((mask_ >> 5) & 0x07U));
}

void NesPpu::renderBackdropPixel(int x)
{
    uint8_t color = palette_[0];
    if ((v_ & 0x3F00U) == 0x3F00U) {
        color = paletteRead(static_cast<uint8_t>(v_ & 0x1FU));
    }
    color = static_cast<uint8_t>(color & 0x3FU);
    frameBuffer_.at(x, scanline_) = nesRenderColor(color, region_,
        (mask_ & 0x01U) != 0, static_cast<uint8_t>((mask_ >> 5) & 0x07U));
}

void NesPpu::beginSpriteEvaluation()
{
    secondaryOam_.fill(0xFF);
    secondaryIndex_.fill(0xFF);
    evalM_ = 0;
    evalN_ = 0;
    evalByte_ = 0;
    evalCopying_ = false;
    evalValue_ = 0;
}

void NesPpu::spriteEvaluationDot(int dot)
{
    if (evalM_ >= 64) {
        return;
    }
    const bool odd = (dot & 1) != 0;
    if (!evalCopying_) {
        if (odd) {
            const uint8_t offset = static_cast<uint8_t>((oamAddr_ + evalM_ * 4) & 0xFF);
            evalValue_ = oam_[offset];
            return;
        }
        const int height = (ctrl_ & 0x20U) != 0 ? 16 : 8;
        const bool inRange = static_cast<int>(evalValue_) <= scanline_
            && scanline_ < static_cast<int>(evalValue_) + height;
        if (evalN_ < 8) {
            if (inRange) {
                secondaryOam_[static_cast<std::size_t>(evalN_ * 4)] = evalValue_;
                secondaryIndex_[static_cast<std::size_t>(evalN_)] =
                    static_cast<uint8_t>(evalM_);
                evalCopying_ = true;
                evalByte_ = 1;
            } else {
                ++evalM_;
            }
        } else {
            if (inRange) {
                spriteOverflow_ = true;
            }
            ++evalM_;
        }
        return;
    }

    const uint8_t offset = static_cast<uint8_t>(
        (oamAddr_ + evalM_ * 4 + evalByte_) & 0xFF);
    if (odd) {
        evalValue_ = oam_[offset];
        return;
    }
    secondaryOam_[static_cast<std::size_t>(evalN_ * 4 + evalByte_)] = evalValue_;
    if (evalByte_ == 3) {
        evalCopying_ = false;
        ++evalN_;
        ++evalM_;
        evalByte_ = 0;
    } else {
        ++evalByte_;
    }
}

void NesPpu::fetchSpriteSlot(int slot)
{
    Sprite sprite;
    if (slot < secondaryCount_) {
        const std::size_t base = static_cast<std::size_t>(slot * 4);
        const uint8_t y = secondaryOam_[base];
        const uint8_t tile = secondaryOam_[base + 1];
        const uint8_t attr = secondaryOam_[base + 2];
        const uint8_t x = secondaryOam_[base + 3];
        const int height = (ctrl_ & 0x20U) != 0 ? 16 : 8;
        int row = scanline_ - static_cast<int>(y);
        if (row >= 0 && row < height) {
            if ((attr & 0x80U) != 0) {
                row = height - 1 - row;
            }
            uint16_t address = 0;
            if (height == 16) {
                const uint16_t bank = (tile & 0x01U) != 0 ? 0x1000U : 0x0000U;
                const uint8_t index = static_cast<uint8_t>(
                    (tile & 0xFEU) + (row >= 8 ? 1 : 0));
                address = static_cast<uint16_t>(bank
                    | (static_cast<uint16_t>(index) << 4)
                    | static_cast<uint16_t>(row & 7));
            } else {
                const uint16_t bank = (ctrl_ & 0x08U) != 0 ? 0x1000U : 0x0000U;
                address = static_cast<uint16_t>(bank
                    | (static_cast<uint16_t>(tile) << 4)
                    | static_cast<uint16_t>(row));
            }
            uint8_t low = readPpuMemory(address);
            uint8_t high = readPpuMemory(static_cast<uint16_t>(address + 8U));
            if ((attr & 0x40U) != 0) {
                low = reverseBits(low);
                high = reverseBits(high);
            }
            sprite.active = true;
            sprite.isSprite0 = secondaryIndex_[static_cast<std::size_t>(slot)] == 0;
            sprite.x = x;
            sprite.attr = attr;
            sprite.low = low;
            sprite.high = high;
        }
    }
    sprites_[static_cast<std::size_t>(slot)] = sprite;
}

}  // namespace qnemu
