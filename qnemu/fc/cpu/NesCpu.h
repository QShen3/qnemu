/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstdint>

#include "qnemu/fc/cpu/CpuBus.h"

namespace qnemu
{

namespace NesCpuFlags
{
inline constexpr uint8_t carry = 0x01;
inline constexpr uint8_t zero = 0x02;
inline constexpr uint8_t interruptDisable = 0x04;
inline constexpr uint8_t decimal = 0x08;
inline constexpr uint8_t breakFlag = 0x10;
inline constexpr uint8_t unused = 0x20;
inline constexpr uint8_t overflow = 0x40;
inline constexpr uint8_t negative = 0x80;
}  // namespace NesCpuFlags

/// Register file of the Ricoh 2A03 (6502 without decimal mode).
// NOLINTBEGIN(misc-non-private-member-variables-in-classes)
struct NesCpuRegisters
{
    uint8_t a = 0x00;
    uint8_t x = 0x00;
    uint8_t y = 0x00;
    uint8_t sp = 0xFD;
    uint8_t p = 0x24;
    uint16_t pc = 0x0000;
};
// NOLINTEND(misc-non-private-member-variables-in-classes)

/**
 * Cycle-stepped Ricoh 2A03 CPU core.
 *
 * Executes one instruction per step() (or services a pending NMI/IRQ or idles
 * while the bus stalls for OAM DMA).  The core is deterministic, single
 * threaded and Qt-free.  All 151 documented opcodes and the stable unofficial
 * opcodes are implemented with dummy reads/writes matching 6502 bus timing.
 */
class NesCpu
{
public:
    explicit NesCpu(CpuBus& bus);
    ~NesCpu() = default;

    NesCpu(const NesCpu&) = delete;
    NesCpu& operator=(const NesCpu&) = delete;

    /// Power/reset sequence (7 cycles; PC loaded from $FFFC/$FFFD).
    void reset();

    /// Execute one instruction, service an interrupt, or idle one stalled cycle.
    void step();

    const NesCpuRegisters& registers() const { return registers_; }
    NesCpuRegisters& registers() { return registers_; }

    uint64_t cycles() const { return cycles_; }
    void setCycles(uint64_t cycles) { cycles_ = cycles; }

    bool isJammed() const { return jammed_; }
    uint64_t invalidOpcodeCount() const { return invalidOpcodeCount_; }

private:
    enum class Mode : uint8_t
    {
        IMP,
        ACC,
        IMM,
        ZP,
        ZPX,
        ZPY,
        ABS,
        ABSX,
        ABSY,
        IND,
        INDX,
        INDY,
        REL,
    };

    enum class Op : uint8_t
    {
        ADC, ALR, ANC, AND, ARR, ASL, AXS, BCC, BCS, BEQ, BIT, BMI, BNE,
        BPL, BRK, BVC, BVS, CLC, CLD, CLI, CLV, CMP, CPX, CPY, DCP, DEC,
        DEX, DEY, EOR, INC, INX, INY, ISC, JMP, JSR, KIL, LAS, LAX, LDA,
        LDX, LDY, LSR, NOP, ORA, PHA, PHP, PLA, PLP, RLA, ROL, ROR, RRA,
        RTI, RTS, SAX, SBC, SEC, SED, SEI, SHA, SHX, SHY, SLO, SRE, STA,
        STX, STY, TAS, TAX, TAY, TSX, TXA, TXS, TYA, XAA,
    };

    struct OpcodeEntry
    {
        Op op;
        Mode mode;
    };

    static const OpcodeEntry* opcodeTable();

    // Bus cycle primitives.  Each consumes one CPU cycle and samples NMI.
    uint8_t read(uint16_t address);
    void write(uint16_t address, uint8_t value);
    void tick();
    uint8_t fetch8();
    uint16_t fetch16();
    void pollNmi();

    void push(uint8_t value);
    uint8_t pop();
    void interruptSequence(uint16_t vector);

    // Addressing helpers; each performs the operand fetches and dummy reads.
    uint16_t effectiveAddress(Mode mode, bool alwaysDummyRead);
    void branch(bool taken);
    void execute(uint8_t opcode);
    void executeReadOp(Op op, uint8_t value);
    void executeUnstableStore(Op op, Mode mode);

    // ALU and flag helpers.
    void setFlag(uint8_t flag, bool value);
    bool flag(uint8_t flag) const { return (registers_.p & flag) != 0; }
    void setNZ(uint8_t value);
    void adc(uint8_t value);
    void sbc(uint8_t value);
    void compare(uint8_t registerValue, uint8_t value);
    uint8_t asl(uint8_t value);
    uint8_t lsr(uint8_t value);
    uint8_t rol(uint8_t value);
    uint8_t ror(uint8_t value);
    uint8_t inc(uint8_t value);
    uint8_t dec(uint8_t value);
    uint8_t andWith(uint8_t value);
    uint8_t ora(uint8_t value);
    uint8_t eor(uint8_t value);

    CpuBus& bus;
    NesCpuRegisters registers_;

    bool nmiLine_ = false;
    bool nmiPending_ = false;
    bool jammed_ = false;
    uint64_t cycles_ = 0;
    uint64_t invalidOpcodeCount_ = 0;
};

}  // namespace qnemu
