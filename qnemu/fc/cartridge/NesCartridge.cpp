/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/fc/cartridge/NesCartridge.h"

#include <fstream>
#include <stdexcept>
#include <utility>

#include "qnemu/fc/cartridge/mapper/NesNrom.h"

namespace qnemu
{

namespace
{

std::unique_ptr<NesMapper> createMapper(const NesHeader& header,
    std::vector<uint8_t> prgRom, std::vector<uint8_t> chrRom)
{
    switch (header.mapper) {
    case 0:
        return std::make_unique<NesNrom>(header, std::move(prgRom), std::move(chrRom));
    default:
        throw std::runtime_error("Unsupported FC mapper: "
            + std::to_string(static_cast<unsigned>(header.mapper)));
    }
}

}  // namespace

void NesCartridge::load(const std::string& path)
{
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input.is_open()) {
        throw std::runtime_error("Cannot open FC ROM file: " + path);
    }
    const std::streamsize size = input.tellg();
    if (size < 0) {
        throw std::runtime_error("Cannot determine FC ROM size: " + path);
    }
    input.seekg(0, std::ios::beg);
    std::vector<uint8_t> data(static_cast<std::size_t>(size));
    if (size > 0) {
        input.read(reinterpret_cast<char*>(data.data()), size);
    }
    if (!input) {
        throw std::runtime_error("Cannot read FC ROM file: " + path);
    }
    loadData(data);
}

void NesCartridge::load(const std::vector<uint8_t>& data)
{
    loadData(data);
}

void NesCartridge::loadData(const std::vector<uint8_t>& data)
{
    const NesHeader header = parseNesHeader(data.data(), data.size());
    const auto prgBegin = data.begin() + static_cast<std::ptrdiff_t>(header.prgRomOffset);
    const auto prgEnd = prgBegin + static_cast<std::ptrdiff_t>(header.prgRomSize);
    const auto chrBegin = data.begin() + static_cast<std::ptrdiff_t>(header.chrRomOffset);
    const auto chrEnd = chrBegin + static_cast<std::ptrdiff_t>(header.chrRomSize);

    std::vector<uint8_t> prgRom(prgBegin, prgEnd);
    std::vector<uint8_t> chrRom(chrBegin, chrEnd);
    std::unique_ptr<NesMapper> mapper =
        createMapper(header, std::move(prgRom), std::move(chrRom));

    header_ = header;
    mapper_ = std::move(mapper);
    mapper_->reset();
}

void NesCartridge::reset()
{
    if (mapper_) {
        mapper_->reset();
    }
}

uint8_t NesCartridge::prgRead(uint16_t address)
{
    return mapper_ ? mapper_->prgRead(address) : 0xFF;
}

void NesCartridge::prgWrite(uint16_t address, uint8_t value)
{
    if (mapper_) {
        mapper_->prgWrite(address, value);
    }
}

uint8_t NesCartridge::chrRead(uint16_t address)
{
    return mapper_ ? mapper_->chrRead(address) : 0xFF;
}

void NesCartridge::chrWrite(uint16_t address, uint8_t value)
{
    if (mapper_) {
        mapper_->chrWrite(address, value);
    }
}

uint8_t NesCartridge::nametableRead(uint16_t address)
{
    return mapper_ ? mapper_->nametableRead(address) : 0xFF;
}

void NesCartridge::nametableWrite(uint16_t address, uint8_t value)
{
    if (mapper_) {
        mapper_->nametableWrite(address, value);
    }
}

void NesCartridge::cpuCycle()
{
    if (mapper_) {
        mapper_->cpuCycle();
    }
}

void NesCartridge::ppuAddress(uint16_t address)
{
    if (mapper_) {
        mapper_->ppuAddress(address);
    }
}

bool NesCartridge::irqLine() const
{
    return mapper_ && mapper_->irqLine();
}

const SoundSourceInterface* NesCartridge::audio() const
{
    return mapper_ ? mapper_->audio() : nullptr;
}

bool NesCartridge::hasBattery() const
{
    return mapper_ && mapper_->hasBattery();
}

std::size_t NesCartridge::ramSize() const
{
    return mapper_ ? mapper_->ramSize() : 0;
}

std::vector<uint8_t> NesCartridge::dumpRam() const
{
    return mapper_ ? mapper_->dumpRam() : std::vector<uint8_t> {};
}

void NesCartridge::loadRam(const std::vector<uint8_t>& data)
{
    if (mapper_) {
        mapper_->loadRam(data);
    }
}

}  // namespace qnemu
