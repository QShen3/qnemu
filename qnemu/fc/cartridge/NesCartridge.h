/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "qnemu/fc/cartridge/NesHeader.h"
#include "qnemu/fc/cartridge/NesMapper.h"
#include "qnemu/save/SaveTarget.h"

namespace qnemu
{

/**
 * Loaded FC cartridge image plus its mapper.
 *
 * The PPU and CPU bus keep a reference to this object for the lifetime of the
 * session; loading a different image swaps the mapper inside it.  The
 * cartridge itself implements SaveTarget so battery-backed PRG-RAM is exposed
 * to SaveManager unchanged.
 */
class NesCartridge final : public SaveTarget
{
public:
    NesCartridge() = default;

    void load(const std::string& path);
    void load(const std::vector<uint8_t>& data);
    void reset();

    bool loaded() const { return mapper_ != nullptr; }
    const NesHeader& header() const { return header_; }
    uint16_t mapperNumber() const { return mapper_ ? mapper_->mapperNumber() : 0; }

    uint8_t prgRead(uint16_t address);
    void prgWrite(uint16_t address, uint8_t value);
    uint8_t chrRead(uint16_t address);
    void chrWrite(uint16_t address, uint8_t value);
    uint8_t nametableRead(uint16_t address);
    void nametableWrite(uint16_t address, uint8_t value);
    void cpuCycle();
    void ppuAddress(uint16_t address);
    bool irqLine() const;
    const SoundSourceInterface* audio() const;

    bool hasBattery() const override;
    std::size_t ramSize() const override;
    std::vector<uint8_t> dumpRam() const override;
    void loadRam(const std::vector<uint8_t>& data) override;

private:
    void loadData(const std::vector<uint8_t>& data);

    NesHeader header_;
    std::unique_ptr<NesMapper> mapper_;
};

}  // namespace qnemu
