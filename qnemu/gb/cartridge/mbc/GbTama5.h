/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "qnemu/gb/cartridge/mbc/GbMbcInterface.h"
#include "qnemu/gb/const.h"

namespace qnemu
{

/**
 * TAMA5: Bandai's custom cartridge hardware used only by Game de Hakken!!
 * Tamagotchi - Osutchi to Mesutchi.
 *
 * The Game Boy reaches the chip through two addresses in $A000-$BFFF:
 * $A001 selects one of sixteen 4-bit registers and $A000 reads or writes
 * its nibble.  Registers 0/1 select the 16 KiB bank mapped at $4000-$7FFF.
 * Registers 4-7 hold the two data nibbles and two address/command nibbles;
 * writing register 7 executes a RAM access, a TAMA6 command or an RTC
 * register transfer.  Registers $C/$D expose the low/high nibbles of the
 * data-out byte, and register $A reports the chip as active.
 *
 * The TC8521AM-compatible RTC is modelled as four pages of thirteen
 * 4-bit registers: timer (0), alarm (1) and two free pages (2, 3).
 * TAMA6 commands stop/start and read/set minutes and hours, and enable or
 * disable the alarm; transparent RTC accesses use register 4 as the
 * register index, register 5 as write data and register 7 as the
 * operation (bits 1-2 select the page, bit 0 selects read).
 */
class GbTama5 : public GbMbcInterface
{
public:
    static constexpr uint16_t registerDataAddress = 0xA000;
    static constexpr uint16_t registerSelectAddress = 0xA001;
    static constexpr uint16_t externalRamStart = 0xA000;
    static constexpr uint16_t externalRamEnd = 0xBFFF;

    static constexpr std::size_t ramSizeBytes = 32;
    static constexpr std::size_t rtcPageCount = 4;
    static constexpr std::size_t rtcRegisterCount = 13;
    static constexpr std::size_t rtcPayloadSize =
        rtcPageCount * rtcRegisterCount + 1;

    static constexpr uint8_t registerRomBankLow = 0x0;
    static constexpr uint8_t registerRomBankHigh = 0x1;
    static constexpr uint8_t registerWriteLow = 0x4;
    static constexpr uint8_t registerWriteHigh = 0x5;
    static constexpr uint8_t registerAddressHigh = 0x6;
    static constexpr uint8_t registerAddressLow = 0x7;
    static constexpr uint8_t registerActive = 0xA;
    static constexpr uint8_t registerReadLow = 0xC;
    static constexpr uint8_t registerReadHigh = 0xD;

    static constexpr uint8_t rtcPageTimer = 0;
    static constexpr uint8_t rtcPageAlarm = 1;
    static constexpr uint8_t rtcPageFree0 = 2;
    static constexpr uint8_t rtcPageFree1 = 3;

    GbTama5() = delete;
    GbTama5(std::vector<std::array<uint8_t, RomBankSize>>&& romBanks,
        std::vector<std::array<uint8_t, RamBankSize>>&& ramBanks, uint8_t type);
    ~GbTama5() override;

    uint8_t read(uint16_t address) const override;
    void write(uint16_t address, const uint8_t value) override;
    void step() override;
    void reset() override;

    bool hasBattery() const override;
    std::size_t ramSize() const override;
    std::vector<uint8_t> dumpRam() const override;
    void loadRam(const std::vector<uint8_t>& data) override;

    bool hasRtc() const override;
    std::vector<uint8_t> dumpRtc() override;
    void loadRtc(const std::vector<uint8_t>& data) override;
    void advanceRtc(uint64_t seconds) override;

private:
    using RtcPage = std::array<uint8_t, rtcRegisterCount>;

    void executeCommand();
    void executeTama6Command(uint8_t command);
    void accessRtc(uint8_t operation, uint8_t regIndex, bool isRead);
    void tickSecond();
    void incrementHour();
    void incrementDay();
    void incrementMonth();
    void incrementYear();

    uint8_t readRtcRegister(uint8_t page, uint8_t index) const;
    void writeRtcRegister(uint8_t page, uint8_t index, uint8_t value);
    static uint8_t rtcMask(uint8_t page, uint8_t index);
    bool isLeapYear() const;
    int daysInMonth(int month) const;

    std::vector<std::array<uint8_t, RomBankSize>> romBanks;
    uint8_t type;

    std::array<uint8_t, 8> registers {};
    std::array<uint8_t, ramSizeBytes> ram {};
    uint8_t selectedRegister = 0;
    uint8_t dataOut = 0;

    std::array<RtcPage, rtcPageCount> rtcPages {};
    uint8_t pageRegister = 0;
    bool timerEnabled = false;
    uint32_t rtcCycleAccumulator = 0;
};

}  // namespace qnemu
