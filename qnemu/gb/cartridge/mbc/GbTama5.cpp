/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "qnemu/gb/cartridge/mbc/GbTama5.h"

namespace qnemu
{

namespace
{

constexpr uint8_t rtcPageRegisterIndex = 0xD;

constexpr uint8_t pageSelectMask = 0x03;
constexpr uint8_t alarmEnableBit = 0x04;
constexpr uint8_t timerEnableBit = 0x08;

constexpr uint8_t rtcTimerRegisterCount = 13;
constexpr uint8_t rtcSharedRegisterStart = 0xD;

constexpr uint8_t timerPageSecondOnes = 0x0;
constexpr uint8_t timerPageSecondTens = 0x1;
constexpr uint8_t timerPageMinuteOnes = 0x2;
constexpr uint8_t timerPageMinuteTens = 0x3;
constexpr uint8_t timerPageHourOnes = 0x4;
constexpr uint8_t timerPageHourTens = 0x5;
constexpr uint8_t timerPageWeek = 0x6;
constexpr uint8_t timerPageDayOnes = 0x7;
constexpr uint8_t timerPageDayTens = 0x8;
constexpr uint8_t timerPageMonthOnes = 0x9;
constexpr uint8_t timerPageMonthTens = 0xA;
constexpr uint8_t timerPageYearOnes = 0xB;
constexpr uint8_t timerPageYearTens = 0xC;

constexpr uint8_t alarmPage24Hour = 0xA;
constexpr uint8_t alarmPageLeapYear = 0xB;

constexpr uint8_t tama6DisableTimer = 0x00;
constexpr uint8_t tama6EnableTimer = 0x01;
constexpr uint8_t tama6WriteMinutes = 0x04;
constexpr uint8_t tama6WriteHours = 0x05;
constexpr uint8_t tama6ReadMinutes = 0x06;
constexpr uint8_t tama6ReadHours = 0x07;
constexpr uint8_t tama6DisableAlarm = 0x10;
constexpr uint8_t tama6EnableAlarm = 0x11;

constexpr std::array<uint8_t, rtcTimerRegisterCount> timerMasks = {
    0xF, 0x7, 0xF, 0x7, 0xF, 0x3, 0x7, 0xF, 0x3, 0xF, 0x1, 0xF, 0xF,
};

constexpr std::array<uint8_t, rtcTimerRegisterCount> alarmMasks = {
    0x0, 0x0, 0xF, 0x7, 0xF, 0x3, 0x7, 0xF, 0x3, 0x0, 0x1, 0x3, 0x0,
};

constexpr std::array<uint8_t, 13> daysPerMonth = {
    0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31,
};

}  // namespace

GbTama5::GbTama5(std::vector<std::array<uint8_t, RomBankSize>>&& romBanks,
        std::vector<std::array<uint8_t, RamBankSize>>&& ramBanks, uint8_t type) :
    romBanks(std::move(romBanks)),
    type(type)
{
    static_cast<void>(ramBanks);
    ram.fill(0xFF);
    GbTama5::reset();
}

GbTama5::~GbTama5() = default;

uint8_t GbTama5::read(uint16_t address) const
{
    if (address < RomBankSize) {
        if (romBanks.empty()) {
            return 0xFF;
        }
        return romBanks.at(0).at(address);
    }

    if (address < externalRamStart) {
        if (romBanks.empty()) {
            return 0xFF;
        }
        const std::size_t bankNumber = static_cast<std::size_t>(
            (registers.at(registerRomBankLow) & 0x0F)
            | ((registers.at(registerRomBankHigh) & 0x01) << 4));
        const std::size_t bank = bankNumber & (romBanks.size() - 1);
        return romBanks.at(bank).at(address - RomBankSize);
    }

    if (address >= externalRamStart && address <= externalRamEnd) {
        if ((address & 0x01) != 0) {
            return 0xFF;
        }
        uint8_t value = 0xF1;
        switch (selectedRegister) {
        case registerActive:
            value = 0xF1;
            break;
        case registerReadLow:
            value = static_cast<uint8_t>(0xF0 | (dataOut & 0x0F));
            break;
        case registerReadHigh:
            value = static_cast<uint8_t>(0xF0 | ((dataOut >> 4) & 0x0F));
            break;
        default:
            value = 0xF1;
            break;
        }
        return value;
    }

    assert(false && "Wrong address");
    return 0xFF;
}

void GbTama5::write(uint16_t address, const uint8_t value)
{
    if (address < 0x8000) {
        // TAMA5 has no memory-mapped ROM-bank registers in the ROM area.
        return;
    }

    if (address >= externalRamStart && address <= externalRamEnd) {
        if ((address & 0x01) != 0) {
            selectedRegister = static_cast<uint8_t>(value & 0x0F);
            return;
        }

        const uint8_t nibble = static_cast<uint8_t>(value & 0x0F);
        if (selectedRegister >= registers.size()) {
            return;
        }
        registers.at(selectedRegister) = nibble;
        if (selectedRegister == registerAddressLow) {
            executeCommand();
        }
        return;
    }

    assert(false && "Wrong address");
}

void GbTama5::step()
{
    if (!timerEnabled) {
        return;
    }
    if (++rtcCycleAccumulator < CpuFrequency) {
        return;
    }
    rtcCycleAccumulator = 0;
    tickSecond();
}

void GbTama5::reset()
{
    registers.fill(0);
    selectedRegister = 0;
    dataOut = 0;

    for (auto& page : rtcPages) {
        page.fill(0);
    }
    pageRegister = 0;
    timerEnabled = false;
    rtcCycleAccumulator = 0;
}

bool GbTama5::hasBattery() const
{
    return type == 0xFD;
}

std::size_t GbTama5::ramSize() const
{
    return ramSizeBytes;
}

std::vector<uint8_t> GbTama5::dumpRam() const
{
    return std::vector<uint8_t>(ram.begin(), ram.end());
}

void GbTama5::loadRam(const std::vector<uint8_t>& data)
{
    for (std::size_t i = 0; i < ram.size(); ++i) {
        ram.at(i) = i < data.size() ? data.at(i) : 0xFF;
    }
}

bool GbTama5::hasRtc() const
{
    return type == 0xFD;
}

std::vector<uint8_t> GbTama5::dumpRtc()
{
    std::vector<uint8_t> data;
    data.reserve(rtcPayloadSize);
    for (std::size_t page = 0; page < rtcPageCount; ++page) {
        for (std::size_t index = 0; index < rtcRegisterCount; ++index) {
            data.push_back(static_cast<uint8_t>(
                rtcPages.at(page).at(index) & rtcMask(static_cast<uint8_t>(page),
                    static_cast<uint8_t>(index))));
        }
    }
    data.push_back(static_cast<uint8_t>(pageRegister & 0x0F));
    return data;
}

void GbTama5::loadRtc(const std::vector<uint8_t>& data)
{
    if (data.size() < rtcPayloadSize) {
        return;
    }
    std::size_t offset = 0;
    for (std::size_t page = 0; page < rtcPageCount; ++page) {
        for (std::size_t index = 0; index < rtcRegisterCount; ++index) {
            rtcPages.at(page).at(index) = static_cast<uint8_t>(
                data.at(offset++) & rtcMask(static_cast<uint8_t>(page),
                    static_cast<uint8_t>(index)));
        }
    }
    pageRegister = static_cast<uint8_t>(data.at(offset) & 0x0F);
    timerEnabled = (pageRegister & timerEnableBit) != 0;
    rtcCycleAccumulator = 0;
}

void GbTama5::advanceRtc(uint64_t seconds)
{
    if (!timerEnabled) {
        return;
    }
    for (uint64_t i = 0; i < seconds; ++i) {
        tickSecond();
    }
}

void GbTama5::executeCommand()
{
    const uint8_t commandHigh = registers.at(registerAddressHigh);
    const uint8_t commandLow = registers.at(registerAddressLow);
    const uint8_t dataIn = static_cast<uint8_t>(
        (registers.at(registerWriteHigh) << 4)
        | registers.at(registerWriteLow));

    switch (commandHigh >> 1) {
    case 0x0: {
        // $00-$1F: write the 32-byte internal RAM.
        const std::size_t ramAddress = static_cast<std::size_t>(
            ((commandHigh & 0x01) << 4) | commandLow) & (ramSizeBytes - 1);
        ram.at(ramAddress) = dataIn;
        break;
    }
    case 0x1: {
        // $20-$3F: read the 32-byte internal RAM.
        const std::size_t ramAddress = static_cast<std::size_t>(
            ((commandHigh & 0x01) << 4) | commandLow) & (ramSizeBytes - 1);
        dataOut = ram.at(ramAddress);
        break;
    }
    case 0x2:
        // $40-$5F: TAMA6 commands.
        executeTama6Command(static_cast<uint8_t>(
            ((commandHigh & 0x01) << 4) | commandLow));
        break;
    case 0x4:
    case 0x5:
        // $80-$BF: transparent RTC register access.  Register 7 bits 1-2
        // select the page and bit 0 selects read (1) or write (0).
        accessRtc(static_cast<uint8_t>(commandLow & 0x07),
            static_cast<uint8_t>(registers.at(registerWriteLow) & 0x0F),
            (commandLow & 0x01) != 0);
        break;
    default:
        // $60-$7F (and the untested $C0-$FF range) have no modelled effect.
        break;
    }
}

void GbTama5::executeTama6Command(const uint8_t command)
{
    auto& timer = rtcPages.at(rtcPageTimer);
    const uint8_t dataIn = static_cast<uint8_t>(
        (registers.at(registerWriteHigh) << 4)
        | registers.at(registerWriteLow));

    switch (command) {
    case tama6DisableTimer:
        timerEnabled = false;
        pageRegister = static_cast<uint8_t>(pageRegister & ~timerEnableBit);
        break;
    case tama6EnableTimer:
        timerEnabled = true;
        pageRegister = static_cast<uint8_t>(pageRegister | timerEnableBit);
        timer.at(timerPageSecondOnes) = 0;
        timer.at(timerPageSecondTens) = 0;
        rtcCycleAccumulator = 0;
        break;
    case tama6WriteMinutes:
        timer.at(timerPageMinuteOnes) = static_cast<uint8_t>(dataIn & 0x0F);
        timer.at(timerPageMinuteTens) = static_cast<uint8_t>((dataIn >> 4) & 0x07);
        break;
    case tama6WriteHours:
        timer.at(timerPageHourOnes) = static_cast<uint8_t>(dataIn & 0x0F);
        timer.at(timerPageHourTens) = static_cast<uint8_t>((dataIn >> 4) & 0x03);
        break;
    case tama6ReadMinutes:
        dataOut = static_cast<uint8_t>(
            (timer.at(timerPageMinuteTens) << 4)
            | (timer.at(timerPageMinuteOnes) & 0x0F));
        break;
    case tama6ReadHours:
        dataOut = static_cast<uint8_t>(
            (timer.at(timerPageHourTens) << 4)
            | (timer.at(timerPageHourOnes) & 0x0F));
        break;
    case tama6DisableAlarm:
        pageRegister = static_cast<uint8_t>(pageRegister & ~alarmEnableBit);
        break;
    case tama6EnableAlarm:
        pageRegister = static_cast<uint8_t>(pageRegister | alarmEnableBit);
        break;
    default:
        // The game also issues commands $02, $03 and $12 during start-up
        // and clock initialization. They do not alter the timer register
        // model this cartridge needs.
        break;
    }
}

void GbTama5::accessRtc(const uint8_t operation, const uint8_t regIndex,
    const bool isRead)
{
    const uint8_t page = static_cast<uint8_t>((operation >> 1) & pageSelectMask);
    // The TAMA6 updates the PAGE register's page-select bits for every
    // transparent transfer.
    pageRegister = static_cast<uint8_t>((pageRegister & ~pageSelectMask) | page);

    if (isRead) {
        dataOut = readRtcRegister(page, regIndex);
        return;
    }
    writeRtcRegister(page, regIndex,
        static_cast<uint8_t>(registers.at(registerWriteHigh) & 0x0F));
}

uint8_t GbTama5::readRtcRegister(const uint8_t page, const uint8_t index) const
{
    if (index >= rtcRegisterCount) {
        if (index == rtcPageRegisterIndex) {
            return static_cast<uint8_t>(pageRegister
                & (pageSelectMask | alarmEnableBit | timerEnableBit));
        }
        // TEST and RESET are not readable.
        return 0;
    }
    return static_cast<uint8_t>(rtcPages.at(page).at(index) & rtcMask(page, index));
}

void GbTama5::writeRtcRegister(const uint8_t page, const uint8_t index,
    const uint8_t value)
{
    if (index >= rtcSharedRegisterStart) {
        // TAMA6 filters direct writes to the shared PAGE/TEST/RESET registers.
        return;
    }
    rtcPages.at(page).at(index) = static_cast<uint8_t>(value & rtcMask(page, index));
}

uint8_t GbTama5::rtcMask(const uint8_t page, const uint8_t index)
{
    if (index >= rtcSharedRegisterStart) {
        return 0x0;
    }
    if (page == rtcPageTimer) {
        return timerMasks.at(index);
    }
    if (page == rtcPageAlarm) {
        return alarmMasks.at(index);
    }
    return 0x0F;
}

bool GbTama5::isLeapYear() const
{
    return (rtcPages.at(rtcPageAlarm).at(alarmPageLeapYear) & 0x03) == 0;
}

int GbTama5::daysInMonth(const int month) const
{
    if (month < 1 || month > 12) {
        return 31;
    }
    if (month == 2 && isLeapYear()) {
        return 29;
    }
    return daysPerMonth.at(static_cast<std::size_t>(month));
}

void GbTama5::tickSecond()
{
    auto& timer = rtcPages.at(rtcPageTimer);

    const uint8_t secondOnes = static_cast<uint8_t>(timer.at(timerPageSecondOnes) & 0x0F);
    if (secondOnes < 9) {
        timer.at(timerPageSecondOnes) = static_cast<uint8_t>(secondOnes + 1);
        return;
    }
    timer.at(timerPageSecondOnes) = 0;
    const uint8_t secondTens = static_cast<uint8_t>(timer.at(timerPageSecondTens) & 0x07);
    if (secondTens < 5) {
        timer.at(timerPageSecondTens) = static_cast<uint8_t>(secondTens + 1);
        return;
    }
    timer.at(timerPageSecondTens) = 0;

    const uint8_t minuteOnes = static_cast<uint8_t>(timer.at(timerPageMinuteOnes) & 0x0F);
    if (minuteOnes < 9) {
        timer.at(timerPageMinuteOnes) = static_cast<uint8_t>(minuteOnes + 1);
        return;
    }
    timer.at(timerPageMinuteOnes) = 0;
    const uint8_t minuteTens = static_cast<uint8_t>(timer.at(timerPageMinuteTens) & 0x07);
    if (minuteTens < 5) {
        timer.at(timerPageMinuteTens) = static_cast<uint8_t>(minuteTens + 1);
        return;
    }
    timer.at(timerPageMinuteTens) = 0;
    incrementHour();
}

void GbTama5::incrementHour()
{
    auto& timer = rtcPages.at(rtcPageTimer);
    const auto& alarm = rtcPages.at(rtcPageAlarm);
    const bool mode24 = (alarm.at(alarmPage24Hour) & 0x01) != 0;

    const uint8_t hourTens = static_cast<uint8_t>(timer.at(timerPageHourTens) & 0x03);
    const uint8_t hourOnes = static_cast<uint8_t>(timer.at(timerPageHourOnes) & 0x0F);

    uint8_t hour24;
    if (mode24) {
        hour24 = static_cast<uint8_t>((hourTens * 10 + hourOnes) % 24);
        hour24 = static_cast<uint8_t>((hour24 + 1) % 24);
        timer.at(timerPageHourOnes) = static_cast<uint8_t>(hour24 % 10);
        timer.at(timerPageHourTens) = static_cast<uint8_t>(hour24 / 10);
    } else {
        const bool pm = (hourTens & 0x02) != 0;
        const uint8_t hour12 = static_cast<uint8_t>(
            ((hourTens & 0x01) * 10 + hourOnes) % 12);
        const uint8_t next12 = static_cast<uint8_t>((hour12 + 1) % 12);
        const bool nextPm = (hour12 == 11) ? !pm : pm;
        hour24 = static_cast<uint8_t>(next12 + (nextPm ? 12 : 0));
        uint8_t displayHour = next12;
        if (displayHour == 0) {
            displayHour = 12;
        }
        timer.at(timerPageHourOnes) = static_cast<uint8_t>(displayHour % 10);
        timer.at(timerPageHourTens) = static_cast<uint8_t>(
            (displayHour / 10) | (nextPm ? 0x02 : 0x00));
    }

    if (hour24 == 0) {
        incrementDay();
    }
}

void GbTama5::incrementDay()
{
    auto& timer = rtcPages.at(rtcPageTimer);
    timer.at(timerPageWeek) = static_cast<uint8_t>(
        (timer.at(timerPageWeek) + 1) % 7);

    int day = static_cast<int>((timer.at(timerPageDayTens) & 0x03) * 10
        + (timer.at(timerPageDayOnes) & 0x0F));
    const int month = static_cast<int>((timer.at(timerPageMonthTens) & 0x01) * 10
        + (timer.at(timerPageMonthOnes) & 0x0F));
    if (day < 1) {
        day = 1;
    }

    if (day < daysInMonth(month)) {
        ++day;
        timer.at(timerPageDayOnes) = static_cast<uint8_t>(day % 10);
        timer.at(timerPageDayTens) = static_cast<uint8_t>((day / 10) & 0x03);
        return;
    }

    timer.at(timerPageDayOnes) = 1;
    timer.at(timerPageDayTens) = 0;
    incrementMonth();
}

void GbTama5::incrementMonth()
{
    auto& timer = rtcPages.at(rtcPageTimer);
    int month = static_cast<int>((timer.at(timerPageMonthTens) & 0x01) * 10
        + (timer.at(timerPageMonthOnes) & 0x0F));

    if (month == 12) {
        month = 1;
        timer.at(timerPageMonthOnes) = 1;
        timer.at(timerPageMonthTens) = 0;
        incrementYear();
        return;
    }
    if (month < 1 || month > 12) {
        month = 1;
    } else {
        ++month;
    }
    timer.at(timerPageMonthOnes) = static_cast<uint8_t>(month % 10);
    timer.at(timerPageMonthTens) = static_cast<uint8_t>(month / 10);
}

void GbTama5::incrementYear()
{
    auto& timer = rtcPages.at(rtcPageTimer);
    auto& alarm = rtcPages.at(rtcPageAlarm);
    const uint8_t ones = static_cast<uint8_t>(timer.at(timerPageYearOnes) & 0x0F);
    uint8_t tens = static_cast<uint8_t>(timer.at(timerPageYearTens) & 0x0F);
    uint8_t nextOnes = static_cast<uint8_t>(ones + 1);
    if (nextOnes > 9) {
        nextOnes = 0;
        // The game's 1997 epoch is stored as $F0; the real chip counts
        // through $F0-$F9 and then wraps to $20.
        if (tens == 0x0F) {
            tens = 0x02;
        } else {
            tens = static_cast<uint8_t>((tens + 1) % 10);
        }
    }
    timer.at(timerPageYearOnes) = nextOnes;
    timer.at(timerPageYearTens) = tens;
    // The TC8521AM's leap-year counter is independent of the year digits:
    // 0 marks a leap year, and each year advances it modulo 4.
    alarm.at(alarmPageLeapYear) = static_cast<uint8_t>(
        (alarm.at(alarmPageLeapYear) + 1) & 0x03);
}

}  // namespace qnemu
