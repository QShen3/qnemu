/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "qnemu/gb/cartridge/mbc/GbHuc3.h"

namespace qnemu
{

namespace
{

constexpr uint8_t registerScratchStart = 0x00;
constexpr uint8_t registerScratchFlag = 0x06;
constexpr uint8_t registerScratchControl = 0x07;
constexpr uint8_t registerMinutesStart = 0x10;
constexpr uint8_t registerDaysStart = 0x13;
constexpr uint8_t registerToneSelect = 0x26;
constexpr uint8_t registerToneEnable = 0x27;
constexpr uint8_t registerEventMinutesStart = 0x58;
constexpr uint8_t registerEventDaysStart = 0x5B;

constexpr std::size_t minutesNibbleCount = 3;
constexpr std::size_t daysNibbleCount = 3;
constexpr uint16_t minutesPerDay = 1440;
constexpr uint16_t dayCount = 0x1000;
constexpr uint8_t secondsPerMinute = 60;

constexpr uint8_t commandRead = 0x0;
constexpr uint8_t commandReadIncrement = 0x1;
constexpr uint8_t commandWrite = 0x2;
constexpr uint8_t commandWriteIncrement = 0x3;
constexpr uint8_t commandSetAddressLow = 0x4;
constexpr uint8_t commandSetAddressHigh = 0x5;
constexpr uint8_t commandExtended = 0x6;

constexpr uint8_t extendedCopyTime = 0x0;
constexpr uint8_t extendedSetTime = 0x1;
constexpr uint8_t extendedStatus = 0x2;
constexpr uint8_t extendedTone = 0xE;

uint16_t readNibbles(const std::array<uint8_t, GbHuc3::registerCount>& registers,
    uint8_t start, std::size_t count)
{
    uint16_t value = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const uint16_t nibble = static_cast<uint16_t>(registers.at(start + i) & 0x0F);
        value = static_cast<uint16_t>(value | (nibble << (4 * i)));
    }
    return value;
}

void writeNibbles(std::array<uint8_t, GbHuc3::registerCount>& registers,
    uint8_t start, std::size_t count, uint16_t value)
{
    for (std::size_t i = 0; i < count; ++i) {
        registers.at(start + i) = static_cast<uint8_t>((value >> (4 * i)) & 0x0F);
    }
}

}  // namespace

GbHuc3::GbHuc3(std::vector<std::array<uint8_t, RomBankSize>>&& romBanks,
        std::vector<std::array<uint8_t, RamBankSize>>&& ramBanks, uint8_t type,
        std::shared_ptr<GbHuc3Speaker> speakerState,
        std::shared_ptr<GbInfraredLink> infraredLink) :
    romBanks(std::move(romBanks)),
    ramBanks(std::move(ramBanks)),
    type(type),
    speaker(speakerState ? std::move(speakerState)
                         : std::make_shared<GbHuc3Speaker>()),
    infraredLink_(std::move(infraredLink))
{
    GbHuc3::reset();
}

GbHuc3::~GbHuc3()
{
    if (infraredLink_) {
        infraredLink_->setLed(false);
        infraredLink_->reset();
    }
}

uint8_t GbHuc3::read(uint16_t address) const
{
    if (address <= MemoryRomBank01End) {
        if (romBanks.empty()) {
            return 0xFF;
        }
        if (address <= MemoryRomBank00End) {
            return romBanks.at(0).at(address);
        }
        const std::size_t bank = static_cast<std::size_t>(romBankNumber_ & 0x7F)
            & (romBanks.size() - 1);
        return romBanks.at(bank).at(address - MemoryRomBank01Start);
    }

    if (address >= externalRamStart && address <= externalRamEnd) {
        switch (mode_) {
        case modeRamReadOnly:
        case modeRamReadWrite:
            if (ramBanks.empty()) {
                return 0xFF;
            }
            {
                const std::size_t bank = static_cast<std::size_t>(ramBankNumber_)
                    & (ramBanks.size() - 1);
                return ramBanks.at(bank).at(address - externalRamStart);
            }
        case modeRtcResponse:
            // Bits 6-4 echo the mailbox command; D7 is an open-bus bit
            // that usually reads high.
            return static_cast<uint8_t>(0x80 | (commandArgument_ & 0x70)
                | (response_ & 0x0F));
        case modeRtcSemaphore:
            // Ready semaphore: bit 0 is clear while the MCU is busy
            // playing a tone, D7 is open bus high.
            return static_cast<uint8_t>(0x80 | (speaker->isPlaying() ? 0x00 : 0x01));
        case modeInfrared: {
            const bool lightSeen = infraredLink_ && infraredLink_->peerLed();
            return static_cast<uint8_t>(0xC0 | (lightSeen ? 0x01 : 0x00));
        }
        default:
            return 0xFF;
        }
    }

    assert(false && "Wrong address");
    return 0xFF;
}

void GbHuc3::write(uint16_t address, const uint8_t value)
{
    if (address < romBankNumberAddress) {
        const uint8_t nextMode = static_cast<uint8_t>(value & 0x0F);
        if (mode_ == modeInfrared && nextMode != modeInfrared) {
            irOutput_ = 0;
            if (infraredLink_) {
                infraredLink_->setLed(false);
            }
        }
        mode_ = nextMode;
        return;
    }
    if (address < ramBankNumberAddress) {
        romBankNumber_ = static_cast<uint8_t>(value & 0x7F);
        return;
    }
    if (address <= MemoryRomBank01End) {
        if (address < 0x6000) {
            ramBankNumber_ = static_cast<uint8_t>(value & 0x0F);
        }
        // 6000-7FFF is not connected on HuC-3.
        return;
    }

    if (address >= externalRamStart && address <= externalRamEnd) {
        switch (mode_) {
        case modeRamReadOnly:
            return;
        case modeRamReadWrite:
            if (ramBanks.empty()) {
                return;
            }
            {
                const std::size_t bank = static_cast<std::size_t>(ramBankNumber_)
                    & (ramBanks.size() - 1);
                ramBanks.at(bank).at(address - externalRamStart) = value;
            }
            return;
        case modeRtcCommand:
            // D7 is not connected to the HuC-3 chip.
            commandArgument_ = static_cast<uint8_t>(value & 0x7F);
            return;
        case modeRtcResponse:
            return;
        case modeRtcSemaphore:
            // Clearing the semaphore asks the RTC MCU to execute the
            // command/argument currently held in the mailbox.
            if ((value & 0x01) == 0) {
                executeCommand();
            }
            return;
        case modeInfrared:
            irOutput_ = static_cast<uint8_t>(value & 0x01);
            if (infraredLink_) {
                infraredLink_->setLed(irOutput_ != 0);
            }
            return;
        default:
            return;
        }
    }

    assert(false && "Wrong address");
}

void GbHuc3::step()
{
    speaker->step();

    ++rtcCycleAccumulator_;
    if (rtcCycleAccumulator_ < CpuFrequency) {
        return;
    }
    rtcCycleAccumulator_ = 0;

    ++rtcSeconds_;
    if (rtcSeconds_ < secondsPerMinute) {
        return;
    }
    rtcSeconds_ = 0;
    advanceMinute();
}

void GbHuc3::reset()
{
    speaker->reset();

    mode_ = 0;
    romBankNumber_ = 1;
    ramBankNumber_ = 0;
    commandArgument_ = 0;
    response_ = 0;
    registerIndex_ = 0;
    registers_.fill(0);

    rtcSeconds_ = 0;
    rtcCycleAccumulator_ = 0;
    irOutput_ = 0;

    toneArmed_ = false;
    toneTriggered_ = false;
    toneSelection_ = 0;

    if (infraredLink_) {
        infraredLink_->setLed(false);
        infraredLink_->reset();
    }
}

bool GbHuc3::hasBattery() const
{
    return type == 0xFE;
}

std::size_t GbHuc3::ramSize() const
{
    return ramBanks.size() * RamBankSize;
}

std::vector<uint8_t> GbHuc3::dumpRam() const
{
    std::vector<uint8_t> data;
    data.reserve(ramSize());
    for (const auto& bank : ramBanks) {
        data.insert(data.end(), bank.begin(), bank.end());
    }
    return data;
}

void GbHuc3::loadRam(const std::vector<uint8_t>& data)
{
    std::size_t offset = 0;
    for (auto& bank : ramBanks) {
        for (auto& byte : bank) {
            byte = offset < data.size() ? data.at(offset++) : 0xFF;
        }
    }
}

bool GbHuc3::hasRtc() const
{
    return type == 0xFE;
}

std::vector<uint8_t> GbHuc3::dumpRtc()
{
    std::vector<uint8_t> data;
    data.reserve(registers_.size() + 1);
    for (const uint8_t nibble : registers_) {
        data.push_back(static_cast<uint8_t>(nibble & 0x0F));
    }
    data.push_back(rtcSeconds_);
    return data;
}

void GbHuc3::loadRtc(const std::vector<uint8_t>& data)
{
    if (data.size() < registers_.size()) {
        return;
    }
    for (std::size_t i = 0; i < registers_.size(); ++i) {
        registers_.at(i) = static_cast<uint8_t>(data.at(i) & 0x0F);
    }
    rtcSeconds_ = data.size() > registers_.size()
        ? static_cast<uint8_t>(data.at(registers_.size()) % secondsPerMinute)
        : 0;
    rtcCycleAccumulator_ = 0;
}

void GbHuc3::advanceRtc(uint64_t seconds)
{
    const uint64_t totalSeconds = static_cast<uint64_t>(rtcSeconds_) + seconds;
    const uint64_t minutesToAdd = totalSeconds / secondsPerMinute;
    rtcSeconds_ = static_cast<uint8_t>(totalSeconds % secondsPerMinute);

    const uint64_t totalMinutes = static_cast<uint64_t>(readMinutes()) + minutesToAdd;
    const uint16_t newMinutes = static_cast<uint16_t>(totalMinutes % minutesPerDay);
    const uint64_t dayCarry = totalMinutes / minutesPerDay;
    const uint16_t newDays = static_cast<uint16_t>(
        (static_cast<uint64_t>(readDays()) + dayCarry) & (dayCount - 1));
    storeTime(newMinutes, newDays);
}

bool GbHuc3::takeToneTrigger()
{
    const bool triggered = toneTriggered_;
    toneTriggered_ = false;
    return triggered;
}

void GbHuc3::executeCommand()
{
    const uint8_t command = static_cast<uint8_t>((commandArgument_ >> 4) & 0x07);
    const uint8_t argument = static_cast<uint8_t>(commandArgument_ & 0x0F);
    if (command != commandExtended || argument != extendedTone) {
        toneArmed_ = false;
    }

    switch (command) {
    case commandRead:
        response_ = static_cast<uint8_t>(registers_.at(registerIndex_) & 0x0F);
        break;
    case commandReadIncrement:
        response_ = static_cast<uint8_t>(registers_.at(registerIndex_) & 0x0F);
        ++registerIndex_;
        break;
    case commandWrite:
        writeRegister(registerIndex_, argument);
        break;
    case commandWriteIncrement:
        writeRegister(registerIndex_, argument);
        ++registerIndex_;
        break;
    case commandSetAddressLow:
        registerIndex_ = static_cast<uint8_t>((registerIndex_ & 0xF0) | argument);
        break;
    case commandSetAddressHigh:
        registerIndex_ = static_cast<uint8_t>((registerIndex_ & 0x0F) | (argument << 4));
        break;
    case commandExtended:
        executeExtendedCommand(argument);
        break;
    default:
        // Command 7 has no observable effect.
        break;
    }
}

void GbHuc3::executeExtendedCommand(const uint8_t argument)
{
    switch (argument) {
    case extendedCopyTime:
        copyTimeToScratch();
        break;
    case extendedSetTime:
        setTimeFromScratch();
        break;
    case extendedStatus:
        response_ = 1;
        break;
    case extendedTone:
        handleToneCommand();
        break;
    default:
        break;
    }
}

void GbHuc3::writeRegister(const uint8_t index, const uint8_t value)
{
    registers_.at(index) = static_cast<uint8_t>(value & 0x0F);
}

void GbHuc3::copyTimeToScratch()
{
    for (std::size_t i = 0; i < 6; ++i) {
        registers_.at(registerScratchStart + i) =
            registers_.at(registerMinutesStart + i);
    }
}

void GbHuc3::setTimeFromScratch()
{
    // The MCU only accepts a new time when the scratch flag is 1 and
    // the following register is 0; a successful set clears the flag.
    if (registers_.at(registerScratchFlag) != 1
        || registers_.at(registerScratchControl) != 0) {
        return;
    }

    const uint16_t newMinutes = static_cast<uint16_t>(
        readNibbles(registers_, registerScratchStart, minutesNibbleCount)
        % minutesPerDay);
    const uint16_t newDays = static_cast<uint16_t>(
        readNibbles(registers_, registerScratchStart + minutesNibbleCount,
            daysNibbleCount) & (dayCount - 1));

    const int64_t oldTotal = static_cast<int64_t>(readDays()) * minutesPerDay
        + readMinutes();
    const int64_t newTotal = static_cast<int64_t>(newDays) * minutesPerDay
        + newMinutes;
    const int64_t delta = newTotal - oldTotal;

    const uint16_t eventMinutes = readNibbles(registers_,
        registerEventMinutesStart, minutesNibbleCount) % minutesPerDay;
    const uint16_t eventDays = static_cast<uint16_t>(readNibbles(registers_,
        registerEventDaysStart, daysNibbleCount) & (dayCount - 1));

    constexpr int64_t eventCycle = static_cast<int64_t>(dayCount) * minutesPerDay;
    int64_t eventTotal = static_cast<int64_t>(eventDays) * minutesPerDay
        + eventMinutes + delta;
    eventTotal %= eventCycle;
    if (eventTotal < 0) {
        eventTotal += eventCycle;
    }

    writeNibbles(registers_, registerEventMinutesStart, minutesNibbleCount,
        static_cast<uint16_t>(eventTotal % minutesPerDay));
    writeNibbles(registers_, registerEventDaysStart, daysNibbleCount,
        static_cast<uint16_t>((eventTotal / minutesPerDay) & (dayCount - 1)));

    storeTime(newMinutes, newDays);
    registers_.at(registerScratchFlag) = 0;
}

void GbHuc3::advanceMinute()
{
    uint16_t minutes = static_cast<uint16_t>(readMinutes() + 1U);
    uint16_t days = readDays();
    if (minutes >= minutesPerDay) {
        minutes = 0;
        days = static_cast<uint16_t>((days + 1U) & (dayCount - 1));
    }
    storeTime(minutes, days);
}

void GbHuc3::handleToneCommand()
{
    if (!toneArmed_) {
        toneArmed_ = true;
        return;
    }
    toneArmed_ = false;
    if (registers_.at(registerToneEnable) == 1) {
        toneTriggered_ = true;
        toneSelection_ = static_cast<uint8_t>(registers_.at(registerToneSelect) & 0x03);
        speaker->startTone(toneSelection_);
    }
}

uint16_t GbHuc3::readMinutes() const
{
    return static_cast<uint16_t>(
        readNibbles(registers_, registerMinutesStart, minutesNibbleCount)
        % minutesPerDay);
}

uint16_t GbHuc3::readDays() const
{
    return static_cast<uint16_t>(
        readNibbles(registers_, registerDaysStart, daysNibbleCount)
        & (dayCount - 1));
}

void GbHuc3::storeTime(const uint16_t minutes, const uint16_t days)
{
    writeNibbles(registers_, registerMinutesStart, minutesNibbleCount, minutes);
    writeNibbles(registers_, registerDaysStart, daysNibbleCount, days);
}

}  // namespace qnemu
