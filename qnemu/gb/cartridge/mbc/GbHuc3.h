/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "qnemu/gb/cartridge/mbc/GbHuc3Speaker.h"
#include "qnemu/gb/cartridge/mbc/GbMbcInterface.h"
#include "qnemu/gb/const.h"
#include "qnemu/gb/infrared/GbInfraredLink.h"

namespace qnemu
{

/**
 * HuC-3: Hudson Soft's MBC5-like mapper with RAM banking, a real-time
 * clock, a tone generator and an infrared port.
 *
 * 0000-1FFF selects the external-memory window mode (RAM read-only/RW,
 * RTC command/response/semaphore and IR).  The RTC is accessed through a
 * mailbox protocol operating on a 256-nybble internal register file:
 * commands 0/1 read with/without increment, 2/3 write with/without
 * increment and 6 executes extended commands (time copy/set/status/tone).
 * The time scratch copy lives at $00-$05: minute-of-day (3 nybbles at
 * $10-$12) then the 12-bit day counter (3 nybbles at $13-$15).  Setting
 * the time requires $06 == 1 and $07 == 0 and clears $06; the event time
 * at $58-$5D is shifted by the same delta so its remaining duration is
 * preserved.  Triggering extended command $E twice plays the selected
 * built-in tone through the on-cartridge speaker while the host semaphore
 * reports busy.  In IR mode, bit 0 drives the local LED and reads report
 * $C1 when the peer's LED is lit or $C0 when no light is seen.
 */
class GbHuc3 : public GbMbcInterface
{
public:
    static constexpr uint16_t modeSelectAddress = 0x0000;
    static constexpr uint16_t romBankNumberAddress = 0x2000;
    static constexpr uint16_t ramBankNumberAddress = 0x4000;
    static constexpr uint16_t externalRamStart = 0xA000;
    static constexpr uint16_t externalRamEnd = 0xBFFF;

    static constexpr uint8_t modeRamReadOnly = 0x0;
    static constexpr uint8_t modeRamReadWrite = 0xA;
    static constexpr uint8_t modeRtcCommand = 0xB;
    static constexpr uint8_t modeRtcResponse = 0xC;
    static constexpr uint8_t modeRtcSemaphore = 0xD;
    static constexpr uint8_t modeInfrared = 0xE;

    static constexpr std::size_t registerCount = 256;

    GbHuc3() = delete;
    GbHuc3(std::vector<std::array<uint8_t, RomBankSize>>&& romBanks,
        std::vector<std::array<uint8_t, RamBankSize>>&& ramBanks, uint8_t type,
        std::shared_ptr<GbHuc3Speaker> speaker = nullptr,
        std::shared_ptr<GbInfraredLink> infraredLink = nullptr);
    ~GbHuc3() override;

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

    /// Returns and clears the pending two-step $6E tone trigger.
    bool takeToneTrigger();
    uint8_t toneSelection() const { return toneSelection_; }

private:
    void executeCommand();
    void executeExtendedCommand(uint8_t argument);
    void writeRegister(uint8_t index, uint8_t value);
    void copyTimeToScratch();
    void setTimeFromScratch();
    void advanceMinute();
    void handleToneCommand();

    uint16_t readMinutes() const;
    uint16_t readDays() const;
    void storeTime(uint16_t minutes, uint16_t days);

    std::vector<std::array<uint8_t, RomBankSize>> romBanks;
    std::vector<std::array<uint8_t, RamBankSize>> ramBanks;
    uint8_t type;
    std::shared_ptr<GbHuc3Speaker> speaker;
    std::shared_ptr<GbInfraredLink> infraredLink_;

    uint8_t mode_ = 0;
    uint8_t romBankNumber_ = 1;
    uint8_t ramBankNumber_ = 0;
    uint8_t commandArgument_ = 0;
    uint8_t response_ = 0;
    uint8_t registerIndex_ = 0;
    std::array<uint8_t, registerCount> registers_ {};

    uint8_t rtcSeconds_ = 0;
    uint32_t rtcCycleAccumulator_ = 0;
    uint8_t irOutput_ = 0;

    bool toneArmed_ = false;
    bool toneTriggered_ = false;
    uint8_t toneSelection_ = 0;
};

}  // namespace qnemu
