/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include "qnemu/fc/cpu/NesCpu.h"

#include <cstddef>

namespace qnemu
{

namespace
{

constexpr uint8_t C = NesCpuFlags::carry;
constexpr uint8_t Z = NesCpuFlags::zero;
constexpr uint8_t I = NesCpuFlags::interruptDisable;
constexpr uint8_t D = NesCpuFlags::decimal;
constexpr uint8_t B = NesCpuFlags::breakFlag;
constexpr uint8_t U = NesCpuFlags::unused;
constexpr uint8_t V = NesCpuFlags::overflow;
constexpr uint8_t N = NesCpuFlags::negative;

}  // namespace

const NesCpu::OpcodeEntry* NesCpu::opcodeTable()
{
    using O = Op;
    using M = Mode;
    static const OpcodeEntry table[256] = {
        // 0x00
        {O::BRK, M::IMP}, {O::ORA, M::INDX}, {O::KIL, M::IMP}, {O::SLO, M::INDX},
        {O::NOP, M::ZP}, {O::ORA, M::ZP}, {O::ASL, M::ZP}, {O::SLO, M::ZP},
        {O::PHP, M::IMP}, {O::ORA, M::IMM}, {O::ASL, M::ACC}, {O::ANC, M::IMM},
        {O::NOP, M::ABS}, {O::ORA, M::ABS}, {O::ASL, M::ABS}, {O::SLO, M::ABS},
        // 0x10
        {O::BPL, M::REL}, {O::ORA, M::INDY}, {O::KIL, M::IMP}, {O::SLO, M::INDY},
        {O::NOP, M::ZPX}, {O::ORA, M::ZPX}, {O::ASL, M::ZPX}, {O::SLO, M::ZPX},
        {O::CLC, M::IMP}, {O::ORA, M::ABSY}, {O::NOP, M::IMP}, {O::SLO, M::ABSY},
        {O::NOP, M::ABSX}, {O::ORA, M::ABSX}, {O::ASL, M::ABSX}, {O::SLO, M::ABSX},
        // 0x20
        {O::JSR, M::ABS}, {O::AND, M::INDX}, {O::KIL, M::IMP}, {O::RLA, M::INDX},
        {O::BIT, M::ZP}, {O::AND, M::ZP}, {O::ROL, M::ZP}, {O::RLA, M::ZP},
        {O::PLP, M::IMP}, {O::AND, M::IMM}, {O::ROL, M::ACC}, {O::ANC, M::IMM},
        {O::BIT, M::ABS}, {O::AND, M::ABS}, {O::ROL, M::ABS}, {O::RLA, M::ABS},
        // 0x30
        {O::BMI, M::REL}, {O::AND, M::INDY}, {O::KIL, M::IMP}, {O::RLA, M::INDY},
        {O::NOP, M::ZPX}, {O::AND, M::ZPX}, {O::ROL, M::ZPX}, {O::RLA, M::ZPX},
        {O::SEC, M::IMP}, {O::AND, M::ABSY}, {O::NOP, M::IMP}, {O::RLA, M::ABSY},
        {O::NOP, M::ABSX}, {O::AND, M::ABSX}, {O::ROL, M::ABSX}, {O::RLA, M::ABSX},
        // 0x40
        {O::RTI, M::IMP}, {O::EOR, M::INDX}, {O::KIL, M::IMP}, {O::SRE, M::INDX},
        {O::NOP, M::ZP}, {O::EOR, M::ZP}, {O::LSR, M::ZP}, {O::SRE, M::ZP},
        {O::PHA, M::IMP}, {O::EOR, M::IMM}, {O::LSR, M::ACC}, {O::ALR, M::IMM},
        {O::JMP, M::ABS}, {O::EOR, M::ABS}, {O::LSR, M::ABS}, {O::SRE, M::ABS},
        // 0x50
        {O::BVC, M::REL}, {O::EOR, M::INDY}, {O::KIL, M::IMP}, {O::SRE, M::INDY},
        {O::NOP, M::ZPX}, {O::EOR, M::ZPX}, {O::LSR, M::ZPX}, {O::SRE, M::ZPX},
        {O::CLI, M::IMP}, {O::EOR, M::ABSY}, {O::NOP, M::IMP}, {O::SRE, M::ABSY},
        {O::NOP, M::ABSX}, {O::EOR, M::ABSX}, {O::LSR, M::ABSX}, {O::SRE, M::ABSX},
        // 0x60
        {O::RTS, M::IMP}, {O::ADC, M::INDX}, {O::KIL, M::IMP}, {O::RRA, M::INDX},
        {O::NOP, M::ZP}, {O::ADC, M::ZP}, {O::ROR, M::ZP}, {O::RRA, M::ZP},
        {O::PLA, M::IMP}, {O::ADC, M::IMM}, {O::ROR, M::ACC}, {O::ARR, M::IMM},
        {O::JMP, M::IND}, {O::ADC, M::ABS}, {O::ROR, M::ABS}, {O::RRA, M::ABS},
        // 0x70
        {O::BVS, M::REL}, {O::ADC, M::INDY}, {O::KIL, M::IMP}, {O::RRA, M::INDY},
        {O::NOP, M::ZPX}, {O::ADC, M::ZPX}, {O::ROR, M::ZPX}, {O::RRA, M::ZPX},
        {O::SEI, M::IMP}, {O::ADC, M::ABSY}, {O::NOP, M::IMP}, {O::RRA, M::ABSY},
        {O::NOP, M::ABSX}, {O::ADC, M::ABSX}, {O::ROR, M::ABSX}, {O::RRA, M::ABSX},
        // 0x80
        {O::NOP, M::IMM}, {O::STA, M::INDX}, {O::NOP, M::IMM}, {O::SAX, M::INDX},
        {O::STY, M::ZP}, {O::STA, M::ZP}, {O::STX, M::ZP}, {O::SAX, M::ZP},
        {O::DEY, M::IMP}, {O::NOP, M::IMM}, {O::TXA, M::IMP}, {O::XAA, M::IMM},
        {O::STY, M::ABS}, {O::STA, M::ABS}, {O::STX, M::ABS}, {O::SAX, M::ABS},
        // 0x90
        {O::BCC, M::REL}, {O::STA, M::INDY}, {O::KIL, M::IMP}, {O::SHA, M::INDY},
        {O::STY, M::ZPX}, {O::STA, M::ZPX}, {O::STX, M::ZPY}, {O::SAX, M::ZPY},
        {O::TYA, M::IMP}, {O::STA, M::ABSY}, {O::TXS, M::IMP}, {O::TAS, M::ABSY},
        {O::SHY, M::ABSX}, {O::STA, M::ABSX}, {O::SHX, M::ABSY}, {O::SHA, M::ABSY},
        // 0xA0
        {O::LDY, M::IMM}, {O::LDA, M::INDX}, {O::LDX, M::IMM}, {O::LAX, M::INDX},
        {O::LDY, M::ZP}, {O::LDA, M::ZP}, {O::LDX, M::ZP}, {O::LAX, M::ZP},
        {O::TAY, M::IMP}, {O::LDA, M::IMM}, {O::TAX, M::IMP}, {O::LAX, M::IMM},
        {O::LDY, M::ABS}, {O::LDA, M::ABS}, {O::LDX, M::ABS}, {O::LAX, M::ABS},
        // 0xB0
        {O::BCS, M::REL}, {O::LDA, M::INDY}, {O::KIL, M::IMP}, {O::LAX, M::INDY},
        {O::LDY, M::ZPX}, {O::LDA, M::ZPX}, {O::LDX, M::ZPY}, {O::LAX, M::ZPY},
        {O::CLV, M::IMP}, {O::LDA, M::ABSY}, {O::TSX, M::IMP}, {O::LAS, M::ABSY},
        {O::LDY, M::ABSX}, {O::LDA, M::ABSX}, {O::LDX, M::ABSY}, {O::LAX, M::ABSY},
        // 0xC0
        {O::CPY, M::IMM}, {O::CMP, M::INDX}, {O::NOP, M::IMM}, {O::DCP, M::INDX},
        {O::CPY, M::ZP}, {O::CMP, M::ZP}, {O::DEC, M::ZP}, {O::DCP, M::ZP},
        {O::INY, M::IMP}, {O::CMP, M::IMM}, {O::DEX, M::IMP}, {O::AXS, M::IMM},
        {O::CPY, M::ABS}, {O::CMP, M::ABS}, {O::DEC, M::ABS}, {O::DCP, M::ABS},
        // 0xD0
        {O::BNE, M::REL}, {O::CMP, M::INDY}, {O::KIL, M::IMP}, {O::DCP, M::INDY},
        {O::NOP, M::ZPX}, {O::CMP, M::ZPX}, {O::DEC, M::ZPX}, {O::DCP, M::ZPX},
        {O::CLD, M::IMP}, {O::CMP, M::ABSY}, {O::NOP, M::IMP}, {O::DCP, M::ABSY},
        {O::NOP, M::ABSX}, {O::CMP, M::ABSX}, {O::DEC, M::ABSX}, {O::DCP, M::ABSX},
        // 0xE0
        {O::CPX, M::IMM}, {O::SBC, M::INDX}, {O::NOP, M::IMM}, {O::ISC, M::INDX},
        {O::CPX, M::ZP}, {O::SBC, M::ZP}, {O::INC, M::ZP}, {O::ISC, M::ZP},
        {O::INX, M::IMP}, {O::SBC, M::IMM}, {O::NOP, M::IMP}, {O::SBC, M::IMM},
        {O::CPX, M::ABS}, {O::SBC, M::ABS}, {O::INC, M::ABS}, {O::ISC, M::ABS},
        // 0xF0
        {O::BEQ, M::REL}, {O::SBC, M::INDY}, {O::KIL, M::IMP}, {O::ISC, M::INDY},
        {O::NOP, M::ZPX}, {O::SBC, M::ZPX}, {O::INC, M::ZPX}, {O::ISC, M::ZPX},
        {O::SED, M::IMP}, {O::SBC, M::ABSY}, {O::NOP, M::IMP}, {O::ISC, M::ABSY},
        {O::NOP, M::ABSX}, {O::SBC, M::ABSX}, {O::INC, M::ABSX}, {O::ISC, M::ABSX},
    };
    return table;
}

NesCpu::NesCpu(CpuBus& cpuBus) : bus(cpuBus)
{
    reset();
}

void NesCpu::reset()
{
    registers_ = NesCpuRegisters {};
    registers_.p = static_cast<uint8_t>(U | I);
    registers_.sp = 0xFD;
    cycles_ = 0;
    jammed_ = false;
    invalidOpcodeCount_ = 0;
    nmiPending_ = false;
    nmiLine_ = false;

    // Reset sequence: five internal cycles then fetch the vector.
    for (int index = 0; index < 5; ++index) {
        tick();
    }
    const uint8_t low = read(0xFFFC);
    const uint8_t high = read(0xFFFD);
    registers_.pc = static_cast<uint16_t>(low | (static_cast<uint16_t>(high) << 8));
    nmiLine_ = bus.nmiLine();
    nmiPending_ = false;
}

void NesCpu::step()
{
    if (bus.isStalled() || jammed_) {
        tick();
        return;
    }
    pollNmi();
    if (nmiPending_) {
        nmiPending_ = false;
        interruptSequence(0xFFFA);
        return;
    }
    if (bus.irqLine() && !flag(I)) {
        interruptSequence(0xFFFE);
        return;
    }

    const uint8_t opcode = fetch8();
    execute(opcode);
}

uint8_t NesCpu::read(uint16_t address)
{
    const uint8_t value = bus.read(address);
    ++cycles_;
    pollNmi();
    return value;
}

void NesCpu::write(uint16_t address, uint8_t value)
{
    bus.write(address, value);
    ++cycles_;
    pollNmi();
}

void NesCpu::tick()
{
    bus.tick();
    ++cycles_;
    pollNmi();
}

uint8_t NesCpu::fetch8()
{
    return read(registers_.pc++);
}

uint16_t NesCpu::fetch16()
{
    const uint8_t low = fetch8();
    const uint8_t high = fetch8();
    return static_cast<uint16_t>(low | (static_cast<uint16_t>(high) << 8));
}

void NesCpu::pollNmi()
{
    const bool line = bus.nmiLine();
    if (line && !nmiLine_) {
        nmiPending_ = true;
    }
    nmiLine_ = line;
}

void NesCpu::push(uint8_t value)
{
    write(static_cast<uint16_t>(0x0100U | registers_.sp), value);
    registers_.sp = static_cast<uint8_t>(registers_.sp - 1);
}

uint8_t NesCpu::pop()
{
    registers_.sp = static_cast<uint8_t>(registers_.sp + 1);
    return read(static_cast<uint16_t>(0x0100U | registers_.sp));
}

void NesCpu::interruptSequence(uint16_t vector)
{
    read(registers_.pc);
    read(registers_.pc);
    push(static_cast<uint8_t>(registers_.pc >> 8));
    push(static_cast<uint8_t>(registers_.pc & 0xFF));
    push(static_cast<uint8_t>((registers_.p & ~B) | U));
    setFlag(I, true);
    const uint8_t low = read(vector);
    const uint8_t high = read(static_cast<uint16_t>(vector + 1));
    registers_.pc = static_cast<uint16_t>(low | (static_cast<uint16_t>(high) << 8));
}

uint16_t NesCpu::effectiveAddress(Mode mode, bool alwaysDummyRead)
{
    switch (mode) {
    case Mode::ZP:
        return fetch8();
    case Mode::ZPX: {
        const uint8_t base = fetch8();
        read(base);
        return static_cast<uint16_t>(static_cast<uint8_t>(base + registers_.x));
    }
    case Mode::ZPY: {
        const uint8_t base = fetch8();
        read(base);
        return static_cast<uint16_t>(static_cast<uint8_t>(base + registers_.y));
    }
    case Mode::ABS: {
        const uint8_t low = fetch8();
        const uint8_t high = fetch8();
        return static_cast<uint16_t>(low | (static_cast<uint16_t>(high) << 8));
    }
    case Mode::ABSX: {
        const uint8_t low = fetch8();
        const uint8_t high = fetch8();
        const uint16_t base = static_cast<uint16_t>(low | (static_cast<uint16_t>(high) << 8));
        const uint16_t address = static_cast<uint16_t>(base + registers_.x);
        if (alwaysDummyRead || ((base ^ address) & 0xFF00U) != 0) {
            read(static_cast<uint16_t>((base & 0xFF00U) | (address & 0x00FFU)));
        }
        return address;
    }
    case Mode::ABSY: {
        const uint8_t low = fetch8();
        const uint8_t high = fetch8();
        const uint16_t base = static_cast<uint16_t>(low | (static_cast<uint16_t>(high) << 8));
        const uint16_t address = static_cast<uint16_t>(base + registers_.y);
        if (alwaysDummyRead || ((base ^ address) & 0xFF00U) != 0) {
            read(static_cast<uint16_t>((base & 0xFF00U) | (address & 0x00FFU)));
        }
        return address;
    }
    case Mode::INDX: {
        const uint8_t zeroPage = fetch8();
        read(zeroPage);
        const uint8_t pointer = static_cast<uint8_t>(zeroPage + registers_.x);
        const uint8_t low = read(pointer);
        const uint8_t high = read(static_cast<uint8_t>(pointer + 1));
        return static_cast<uint16_t>(low | (static_cast<uint16_t>(high) << 8));
    }
    case Mode::INDY: {
        const uint8_t zeroPage = fetch8();
        const uint8_t low = read(zeroPage);
        const uint8_t high = read(static_cast<uint8_t>(zeroPage + 1));
        const uint16_t base = static_cast<uint16_t>(low | (static_cast<uint16_t>(high) << 8));
        const uint16_t address = static_cast<uint16_t>(base + registers_.y);
        if (alwaysDummyRead || ((base ^ address) & 0xFF00U) != 0) {
            read(static_cast<uint16_t>((base & 0xFF00U) | (address & 0x00FFU)));
        }
        return address;
    }
    case Mode::IMP:
    case Mode::ACC:
    case Mode::IMM:
    case Mode::IND:
    case Mode::REL:
        return 0;
    }
    return 0;
}

void NesCpu::branch(bool taken)
{
    const int8_t offset = static_cast<int8_t>(fetch8());
    if (!taken) {
        return;
    }
    tick();
    const uint16_t oldPc = registers_.pc;
    const uint16_t newPc = static_cast<uint16_t>(
        static_cast<int32_t>(oldPc) + static_cast<int32_t>(offset));
    if ((oldPc & 0xFF00U) != (newPc & 0xFF00U)) {
        tick();
    }
    registers_.pc = newPc;
}

void NesCpu::execute(uint8_t opcode)
{
    const OpcodeEntry* table = opcodeTable();
    const Op op = table[opcode].op;
    const Mode mode = table[opcode].mode;

    if (op == Op::KIL) {
        jammed_ = true;
        ++invalidOpcodeCount_;
        return;
    }

    switch (op) {
    case Op::BRK: {
        fetch8();
        push(static_cast<uint8_t>(registers_.pc >> 8));
        push(static_cast<uint8_t>(registers_.pc & 0xFF));
        push(static_cast<uint8_t>(registers_.p | B | U));
        setFlag(I, true);
        const uint8_t low = read(0xFFFE);
        const uint8_t high = read(0xFFFF);
        registers_.pc = static_cast<uint16_t>(low | (static_cast<uint16_t>(high) << 8));
        return;
    }
    case Op::JSR: {
        const uint8_t low = fetch8();
        tick();
        push(static_cast<uint8_t>(registers_.pc >> 8));
        push(static_cast<uint8_t>(registers_.pc & 0xFF));
        const uint8_t high = fetch8();
        registers_.pc = static_cast<uint16_t>(low | (static_cast<uint16_t>(high) << 8));
        return;
    }
    case Op::JMP: {
        if (mode == Mode::IND) {
            const uint16_t pointer = fetch16();
            const uint8_t low = read(pointer);
            const uint8_t high = read(static_cast<uint16_t>(
                (pointer & 0xFF00U) | ((pointer + 1U) & 0x00FFU)));
            registers_.pc = static_cast<uint16_t>(low | (static_cast<uint16_t>(high) << 8));
        } else {
            registers_.pc = fetch16();
        }
        return;
    }
    case Op::RTI: {
        tick();
        tick();
        registers_.p = static_cast<uint8_t>((pop() & 0xCF) | U);
        const uint8_t low = pop();
        const uint8_t high = pop();
        registers_.pc = static_cast<uint16_t>(low | (static_cast<uint16_t>(high) << 8));
        return;
    }
    case Op::RTS: {
        tick();
        tick();
        const uint8_t low = pop();
        const uint8_t high = pop();
        tick();
        registers_.pc = static_cast<uint16_t>(
            (low | (static_cast<uint16_t>(high) << 8)) + 1U);
        return;
    }
    case Op::PHA:
        tick();
        push(registers_.a);
        return;
    case Op::PHP:
        tick();
        push(static_cast<uint8_t>(registers_.p | B | U));
        return;
    case Op::PLA:
        tick();
        tick();
        registers_.a = pop();
        setNZ(registers_.a);
        return;
    case Op::PLP:
        tick();
        tick();
        registers_.p = static_cast<uint8_t>((pop() & 0xCF) | U);
        return;
    case Op::BPL:
        branch(!flag(N));
        return;
    case Op::BMI:
        branch(flag(N));
        return;
    case Op::BVC:
        branch(!flag(V));
        return;
    case Op::BVS:
        branch(flag(V));
        return;
    case Op::BCC:
        branch(!flag(C));
        return;
    case Op::BCS:
        branch(flag(C));
        return;
    case Op::BNE:
        branch(!flag(Z));
        return;
    case Op::BEQ:
        branch(flag(Z));
        return;
    case Op::CLC:
        tick();
        setFlag(C, false);
        return;
    case Op::SEC:
        tick();
        setFlag(C, true);
        return;
    case Op::CLI:
        tick();
        setFlag(I, false);
        return;
    case Op::SEI:
        tick();
        setFlag(I, true);
        return;
    case Op::CLV:
        tick();
        setFlag(V, false);
        return;
    case Op::CLD:
        tick();
        setFlag(D, false);
        return;
    case Op::SED:
        tick();
        setFlag(D, true);
        return;
    case Op::TAX:
        tick();
        registers_.x = registers_.a;
        setNZ(registers_.x);
        return;
    case Op::TXA:
        tick();
        registers_.a = registers_.x;
        setNZ(registers_.a);
        return;
    case Op::TAY:
        tick();
        registers_.y = registers_.a;
        setNZ(registers_.y);
        return;
    case Op::TYA:
        tick();
        registers_.a = registers_.y;
        setNZ(registers_.a);
        return;
    case Op::TSX:
        tick();
        registers_.x = registers_.sp;
        setNZ(registers_.x);
        return;
    case Op::TXS:
        tick();
        registers_.sp = registers_.x;
        return;
    case Op::INX:
        tick();
        registers_.x = inc(registers_.x);
        return;
    case Op::INY:
        tick();
        registers_.y = inc(registers_.y);
        return;
    case Op::DEX:
        tick();
        registers_.x = dec(registers_.x);
        return;
    case Op::DEY:
        tick();
        registers_.y = dec(registers_.y);
        return;
    default:
        break;
    }

    if (mode == Mode::ACC) {
        tick();
        switch (op) {
        case Op::ASL:
            registers_.a = asl(registers_.a);
            break;
        case Op::LSR:
            registers_.a = lsr(registers_.a);
            break;
        case Op::ROL:
            registers_.a = rol(registers_.a);
            break;
        case Op::ROR:
            registers_.a = ror(registers_.a);
            break;
        default:
            ++invalidOpcodeCount_;
            break;
        }
        return;
    }

    if (op == Op::NOP) {
        if (mode == Mode::IMP) {
            tick();
        } else if (mode == Mode::IMM) {
            (void)fetch8();
        } else {
            (void)read(effectiveAddress(mode, false));
        }
        return;
    }

    if (op == Op::SHA || op == Op::SHX || op == Op::SHY || op == Op::TAS) {
        executeUnstableStore(op, mode);
        return;
    }

    switch (op) {
    case Op::STA:
    case Op::STX:
    case Op::STY:
    case Op::SAX: {
        const uint16_t address = effectiveAddress(mode, true);
        uint8_t value = 0;
        switch (op) {
        case Op::STA:
            value = registers_.a;
            break;
        case Op::STX:
            value = registers_.x;
            break;
        case Op::STY:
            value = registers_.y;
            break;
        default:
            value = static_cast<uint8_t>(registers_.a & registers_.x);
            break;
        }
        write(address, value);
        return;
    }
    case Op::ASL:
    case Op::LSR:
    case Op::ROL:
    case Op::ROR:
    case Op::INC:
    case Op::DEC:
    case Op::SLO:
    case Op::RLA:
    case Op::SRE:
    case Op::RRA:
    case Op::DCP:
    case Op::ISC: {
        const uint16_t address = effectiveAddress(mode, true);
        const uint8_t oldValue = read(address);
        write(address, oldValue);
        uint8_t result = oldValue;
        switch (op) {
        case Op::ASL:
            result = asl(oldValue);
            break;
        case Op::LSR:
            result = lsr(oldValue);
            break;
        case Op::ROL:
            result = rol(oldValue);
            break;
        case Op::ROR:
            result = ror(oldValue);
            break;
        case Op::INC:
            result = inc(oldValue);
            break;
        case Op::DEC:
            result = dec(oldValue);
            break;
        case Op::SLO:
            result = asl(oldValue);
            registers_.a = ora(result);
            break;
        case Op::RLA:
            result = rol(oldValue);
            registers_.a = andWith(result);
            break;
        case Op::SRE:
            result = lsr(oldValue);
            registers_.a = eor(result);
            break;
        case Op::RRA:
            result = ror(oldValue);
            adc(result);
            break;
        case Op::DCP:
            result = dec(oldValue);
            compare(registers_.a, result);
            break;
        case Op::ISC:
            result = inc(oldValue);
            sbc(result);
            break;
        default:
            break;
        }
        write(address, result);
        return;
    }
    default:
        break;
    }

    // Remaining table entries are read-style operations (including LAX, LAS,
    // BIT and the unofficial immediate ALU opcodes).
    uint8_t value = 0;
    if (mode == Mode::IMM) {
        value = fetch8();
    } else {
        const uint16_t address = effectiveAddress(mode, false);
        value = read(address);
    }
    executeReadOp(op, value);
}

void NesCpu::executeReadOp(Op op, uint8_t value)
{
    switch (op) {
    case Op::ORA:
        registers_.a = ora(value);
        break;
    case Op::AND:
        registers_.a = andWith(value);
        break;
    case Op::EOR:
        registers_.a = eor(value);
        break;
    case Op::ADC:
        adc(value);
        break;
    case Op::SBC:
        sbc(value);
        break;
    case Op::CMP:
        compare(registers_.a, value);
        break;
    case Op::CPX:
        compare(registers_.x, value);
        break;
    case Op::CPY:
        compare(registers_.y, value);
        break;
    case Op::LDA:
        registers_.a = value;
        setNZ(registers_.a);
        break;
    case Op::LDX:
        registers_.x = value;
        setNZ(registers_.x);
        break;
    case Op::LDY:
        registers_.y = value;
        setNZ(registers_.y);
        break;
    case Op::LAX:
        registers_.a = value;
        registers_.x = value;
        setNZ(registers_.a);
        break;
    case Op::LAS: {
        const uint8_t result = static_cast<uint8_t>(value & registers_.sp);
        registers_.a = result;
        registers_.x = result;
        registers_.sp = result;
        setNZ(result);
        break;
    }
    case Op::BIT:
        setFlag(Z, (registers_.a & value) == 0);
        setFlag(N, (value & 0x80) != 0);
        setFlag(V, (value & 0x40) != 0);
        break;
    case Op::ANC:
        registers_.a = andWith(value);
        setFlag(C, (registers_.a & 0x80) != 0);
        break;
    case Op::ALR:
        registers_.a = andWith(value);
        registers_.a = lsr(registers_.a);
        break;
    case Op::ARR: {
        const uint8_t masked = static_cast<uint8_t>(registers_.a & value);
        const uint8_t carryIn = flag(C) ? 0x80 : 0;
        const uint8_t result = static_cast<uint8_t>((masked >> 1) | carryIn);
        registers_.a = result;
        setFlag(N, (result & 0x80) != 0);
        setFlag(Z, result == 0);
        setFlag(C, (result & 0x40) != 0);
        setFlag(V, (((result >> 6) ^ (result >> 5)) & 1) != 0);
        break;
    }
    case Op::AXS: {
        const uint8_t combined = static_cast<uint8_t>(registers_.a & registers_.x);
        const uint8_t result = static_cast<uint8_t>(combined - value);
        setFlag(C, combined >= value);
        registers_.x = result;
        setNZ(result);
        break;
    }
    case Op::XAA:
        registers_.a = static_cast<uint8_t>((registers_.a | 0xEE) & registers_.x & value);
        setNZ(registers_.a);
        break;
    default:
        ++invalidOpcodeCount_;
        break;
    }
}

void NesCpu::executeUnstableStore(Op op, Mode mode)
{
    uint8_t highBase = 0;
    uint16_t base = 0;
    uint8_t index = 0;
    if (op == Op::SHA && mode == Mode::INDY) {
        const uint8_t zeroPage = fetch8();
        const uint8_t low = read(zeroPage);
        const uint8_t high = read(static_cast<uint8_t>(zeroPage + 1));
        base = static_cast<uint16_t>(low | (static_cast<uint16_t>(high) << 8));
        highBase = high;
        index = registers_.y;
    } else {
        const uint8_t low = fetch8();
        const uint8_t high = fetch8();
        base = static_cast<uint16_t>(low | (static_cast<uint16_t>(high) << 8));
        highBase = high;
        index = mode == Mode::ABSY ? registers_.y : registers_.x;
    }

    const uint8_t highPlusOne = static_cast<uint8_t>(highBase + 1);
    uint8_t value = 0;
    switch (op) {
    case Op::SHA:
        value = static_cast<uint8_t>(registers_.a & registers_.x & highPlusOne);
        break;
    case Op::SHX:
        value = static_cast<uint8_t>(registers_.x & highPlusOne);
        break;
    case Op::SHY:
        value = static_cast<uint8_t>(registers_.y & highPlusOne);
        break;
    case Op::TAS:
        registers_.sp = static_cast<uint8_t>(registers_.a & registers_.x);
        value = static_cast<uint8_t>(registers_.sp & highPlusOne);
        break;
    default:
        break;
    }

    const uint16_t target = static_cast<uint16_t>(base + index);
    read(static_cast<uint16_t>((base & 0xFF00U) | (target & 0x00FFU)));
    write(static_cast<uint16_t>(base & 0xFF00U) != static_cast<uint16_t>(target & 0xFF00U)
            ? static_cast<uint16_t>((static_cast<uint16_t>(value) << 8) | (target & 0x00FFU))
            : target,
        value);
}

void NesCpu::setFlag(uint8_t flagMask, bool value)
{
    if (value) {
        registers_.p = static_cast<uint8_t>(registers_.p | flagMask);
    } else {
        registers_.p = static_cast<uint8_t>(registers_.p & static_cast<uint8_t>(~flagMask));
    }
}

void NesCpu::setNZ(uint8_t value)
{
    setFlag(N, (value & 0x80U) != 0);
    setFlag(Z, value == 0);
}

void NesCpu::adc(uint8_t value)
{
    const uint16_t sum = static_cast<uint16_t>(registers_.a)
        + static_cast<uint16_t>(value) + static_cast<uint16_t>(flag(C) ? 1U : 0U);
    setFlag(V, ((~(registers_.a ^ value) & (registers_.a ^ sum)) & 0x80U) != 0);
    setFlag(C, sum > 0xFFU);
    registers_.a = static_cast<uint8_t>(sum);
    setNZ(registers_.a);
}

void NesCpu::sbc(uint8_t value)
{
    adc(static_cast<uint8_t>(value ^ 0xFFU));
}

void NesCpu::compare(uint8_t registerValue, uint8_t value)
{
    const uint8_t result = static_cast<uint8_t>(registerValue - value);
    setFlag(C, registerValue >= value);
    setNZ(result);
}

uint8_t NesCpu::asl(uint8_t value)
{
    setFlag(C, (value & 0x80U) != 0);
    const uint8_t result = static_cast<uint8_t>(value << 1);
    setNZ(result);
    return result;
}

uint8_t NesCpu::lsr(uint8_t value)
{
    setFlag(C, (value & 0x01U) != 0);
    const uint8_t result = static_cast<uint8_t>(value >> 1);
    setNZ(result);
    return result;
}

uint8_t NesCpu::rol(uint8_t value)
{
    const uint8_t carryIn = flag(C) ? 0x01U : 0x00U;
    setFlag(C, (value & 0x80U) != 0);
    const uint8_t result = static_cast<uint8_t>((value << 1) | carryIn);
    setNZ(result);
    return result;
}

uint8_t NesCpu::ror(uint8_t value)
{
    const uint8_t carryIn = flag(C) ? 0x80U : 0x00U;
    setFlag(C, (value & 0x01U) != 0);
    const uint8_t result = static_cast<uint8_t>((value >> 1) | carryIn);
    setNZ(result);
    return result;
}

uint8_t NesCpu::inc(uint8_t value)
{
    const uint8_t result = static_cast<uint8_t>(value + 1U);
    setNZ(result);
    return result;
}

uint8_t NesCpu::dec(uint8_t value)
{
    const uint8_t result = static_cast<uint8_t>(value - 1U);
    setNZ(result);
    return result;
}

uint8_t NesCpu::andWith(uint8_t value)
{
    const uint8_t result = static_cast<uint8_t>(registers_.a & value);
    registers_.a = result;
    setNZ(result);
    return result;
}

uint8_t NesCpu::ora(uint8_t value)
{
    const uint8_t result = static_cast<uint8_t>(registers_.a | value);
    registers_.a = result;
    setNZ(result);
    return result;
}

uint8_t NesCpu::eor(uint8_t value)
{
    const uint8_t result = static_cast<uint8_t>(registers_.a ^ value);
    registers_.a = result;
    setNZ(result);
    return result;
}

}  // namespace qnemu
