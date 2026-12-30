/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <array>
#include <cstdint>
#include <memory>

#include "qnemu/display/FcFrameBuffer.h"
#include "qnemu/fc/FcRegion.h"

namespace qnemu
{

class DisplayInterface;
class NesCartridge;

/**
 * Ricoh 2C02 / 2C07 PPU.
 *
 * Dot-stepped rendering: 341 dots x 262 lines (NTSC) or 312 lines (PAL),
 * loopy v/t/x/w scrolling, background shift registers, per-scanline sprite
 * evaluation and fetch, sprite 0 hit, sprite overflow and the 64-color
 * NTSC/PAL master palettes with greyscale and emphasis.
 */
class NesPpu
{
public:
    static constexpr int Width = 256;
    static constexpr int Height = 240;

    NesPpu(std::shared_ptr<DisplayInterface> display, NesCartridge& cartridge);

    void setRegion(FcRegion region) { region_ = region; }
    FcRegion region() const { return region_; }

    void reset();

    /// Advances the PPU by `dots` PPU clock cycles.
    void stepDots(int dots);

    /// CPU register access, `address` is $2000-$2007 (masked to 3 bits).
    uint8_t readRegister(uint16_t address);
    void writeRegister(uint16_t address, uint8_t value);

    /// NMI output line: asserted while vblank is set and PPUCTRL bit 7 is set.
    bool nmiLine() const { return vblank_ && (ctrl_ & 0x80) != 0; }

    const FcFrameBuffer& frameBuffer() const { return frameBuffer_; }
    uint64_t frameCount() const { return frameCount_; }

    // Test / diagnostics accessors.
    int scanline() const { return scanline_; }
    int dot() const { return dot_; }
    bool vblankFlag() const { return vblank_; }
    bool sprite0HitFlag() const { return sprite0Hit_; }
    bool spriteOverflowFlag() const { return spriteOverflow_; }
    uint16_t vramAddress() const { return v_; }
    uint16_t temporaryAddress() const { return t_; }
    uint8_t fineX() const { return fineX_; }
    bool writeToggle() const { return w_; }
    uint8_t oamByte(uint8_t address) const { return oam_[address]; }
    uint8_t paletteByte(uint8_t address) const { return paletteRead(address); }
    uint8_t oamAddress() const { return oamAddr_; }

private:
    struct Sprite
    {
        bool active = false;
        bool isSprite0 = false;
        uint8_t x = 0;
        uint8_t attr = 0;
        uint8_t low = 0;
        uint8_t high = 0;
    };

    void stepDot();
    void renderPixel(int x);
    void renderBackdropPixel(int x);

    uint8_t readPpuMemory(uint16_t address);
    void writePpuMemory(uint16_t address, uint8_t value);
    uint8_t paletteRead(uint8_t address) const;
    void paletteWrite(uint8_t address, uint8_t value);

    void shiftBackground();
    void fetchNametable();
    void fetchAttribute();
    void fetchPatternLow();
    void fetchPatternHigh();
    void loadBackgroundShifters();
    void incrementCoarseX();
    void incrementY();
    void copyHorizontal();
    void copyVertical();

    void beginSpriteEvaluation();
    void spriteEvaluationDot(int dot);
    void fetchSpriteSlot(int slot);

    DisplayInterface* display_ = nullptr;
    NesCartridge& cartridge_;
    FcRegion region_ = FcRegion::ntsc;

    FcFrameBuffer frameBuffer_;
    uint64_t frameCount_ = 0;

    // PPU registers.
    uint8_t ctrl_ = 0;
    uint8_t mask_ = 0;
    uint8_t oamAddr_ = 0;
    bool vblank_ = false;
    bool sprite0Hit_ = false;
    bool spriteOverflow_ = false;
    uint8_t ioData_ = 0;
    uint8_t readBuffer_ = 0;

    // Loopy registers.
    uint16_t v_ = 0;
    uint16_t t_ = 0;
    uint8_t fineX_ = 0;
    bool w_ = false;

    // Timing.
    int scanline_ = 0;
    int dot_ = 0;
    bool frameOdd_ = false;

    // Memory.
    std::array<uint8_t, 32> palette_ {};
    std::array<uint8_t, 256> oam_ {};

    // Background pipeline.
    uint8_t nextTileId_ = 0;
    uint8_t nextTileAttr_ = 0;
    uint8_t nextTileLow_ = 0;
    uint8_t nextTileHigh_ = 0;
    uint16_t bgShiftLow_ = 0;
    uint16_t bgShiftHigh_ = 0;
    uint16_t bgAttrLow_ = 0;
    uint16_t bgAttrHigh_ = 0;

    // Sprites.
    std::array<Sprite, 8> sprites_ {};
    std::array<uint8_t, 32> secondaryOam_ {};
    std::array<uint8_t, 8> secondaryIndex_ {};
    int secondaryCount_ = 0;

    int evalM_ = 0;
    int evalN_ = 0;
    int evalByte_ = 0;
    bool evalCopying_ = false;
    uint8_t evalValue_ = 0;
};

}  // namespace qnemu
