/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <vector>

#include <gtest/gtest.h>

#include "qnemu/fc/cpu/NesCpu.h"

namespace qnemuTest
{

namespace
{

class TestBus final : public qnemu::CpuBus
{
public:
    TestBus()
    {
        memory[0xFFFC] = 0x00;
        memory[0xFFFD] = 0x80;
    }

    uint8_t read(uint16_t address) override { return memory[address]; }
    void write(uint16_t address, uint8_t value) override { memory[address] = value; }
    void tick() override { ++ticks; }
    bool isStalled() const override { return stalled; }
    bool nmiLine() const override { return nmi; }
    bool irqLine() const override { return irq; }

    std::array<uint8_t, 65536> memory {};
    bool stalled = false;
    bool nmi = false;
    bool irq = false;
    int ticks = 0;
};

struct CpuFixture
{
    void program(std::initializer_list<uint8_t> bytes, uint16_t address = 0x8000)
    {
        std::copy(bytes.begin(), bytes.end(),
            bus.memory.begin() + static_cast<std::ptrdiff_t>(address));
        cpu.registers().pc = address;
        cpu.registers().sp = 0xFD;
        cpu.registers().p = 0x24;
        cpu.registers().a = 0;
        cpu.registers().x = 0;
        cpu.registers().y = 0;
        cpu.setCycles(0);
    }

    TestBus bus;
    qnemu::NesCpu cpu {bus};
};

}  // namespace

TEST(NesCpuTest, ResetLoadsVectorAndStartsAtSevenCycles)
{
    CpuFixture fixture;
    const qnemu::NesCpuRegisters& registers = fixture.cpu.registers();
    EXPECT_EQ(registers.pc, 0x8000);
    EXPECT_EQ(registers.sp, 0xFD);
    EXPECT_EQ(registers.p, 0x24);
    EXPECT_EQ(registers.a, 0);
    EXPECT_EQ(registers.x, 0);
    EXPECT_EQ(registers.y, 0);
    EXPECT_EQ(fixture.cpu.cycles(), 7U);
    EXPECT_EQ(fixture.bus.ticks, 5);
}

TEST(NesCpuTest, ExecutesOfficialProgramWithExactCycles)
{
    CpuFixture fixture;
    fixture.program({0xA9, 0x80,  // LDA #$80
        0x0A,                    // ASL A
        0x69, 0x01,              // ADC #$01
        0x85, 0x10,              // STA $10
        0xA2, 0x02,              // LDX #$02
        0xCA,                    // DEX
        0xD0, 0xFD});            // BNE -3 (loops until X == 0)

    for (int step = 0; step < 9; ++step) {
        fixture.cpu.step();
    }
    const qnemu::NesCpuRegisters& registers = fixture.cpu.registers();
    EXPECT_EQ(registers.a, 0x02);
    EXPECT_EQ(registers.x, 0x00);
    EXPECT_EQ(fixture.bus.memory[0x10], 0x02);
    EXPECT_EQ(registers.pc, 0x800C);
    EXPECT_NE(registers.p & qnemu::NesCpuFlags::zero, 0);
    EXPECT_EQ(fixture.cpu.cycles(), 20U);
}

TEST(NesCpuTest, JmpIndirectWrapsWithinThePointerPage)
{
    CpuFixture fixture;
    fixture.program({0x6C, 0xFF, 0x12});  // JMP ($12FF)
    fixture.bus.memory[0x12FF] = 0x34;
    fixture.bus.memory[0x1200] = 0x12;
    fixture.bus.memory[0x1300] = 0x99;
    fixture.cpu.step();
    EXPECT_EQ(fixture.cpu.registers().pc, 0x1234);
    EXPECT_EQ(fixture.cpu.cycles(), 5U);
}

TEST(NesCpuTest, NmiIsEdgeTriggeredAndTakesSevenCycles)
{
    CpuFixture fixture;
    fixture.program({0xEA});  // NOP at $8000
    fixture.bus.memory[0x1234] = 0xEA;
    fixture.bus.memory[0x1235] = 0xEA;
    fixture.bus.memory[0x1236] = 0xEA;
    fixture.bus.memory[0xFFFA] = 0x34;
    fixture.bus.memory[0xFFFB] = 0x12;

    fixture.bus.nmi = true;
    fixture.cpu.step();  // NMI serviced before the NOP
    EXPECT_EQ(fixture.cpu.registers().pc, 0x1234);
    EXPECT_EQ(fixture.cpu.registers().sp, 0xFA);
    EXPECT_EQ(fixture.cpu.cycles(), 7U);
    EXPECT_EQ(fixture.bus.memory[0x01FD], 0x80);
    EXPECT_EQ(fixture.bus.memory[0x01FC], 0x00);
    EXPECT_EQ(fixture.bus.memory[0x01FB] & 0x30, 0x20);
    EXPECT_EQ(fixture.bus.memory[0x01FB] & 0x10, 0x00);

    // Line still high: no second NMI, normal instruction executes.
    fixture.cpu.step();
    EXPECT_EQ(fixture.cpu.registers().pc, 0x1235);
    EXPECT_EQ(fixture.cpu.cycles(), 9U);

    // A new low-to-high edge triggers another NMI.
    fixture.bus.nmi = false;
    fixture.cpu.step();
    fixture.bus.memory[0x1236] = 0xEA;
    fixture.bus.nmi = true;
    fixture.cpu.step();
    EXPECT_EQ(fixture.cpu.registers().pc, 0x1234);
    EXPECT_EQ(fixture.cpu.registers().sp, 0xF7);
}

TEST(NesCpuTest, IrqHonorsInterruptDisableFlag)
{
    CpuFixture fixture;
    fixture.program({0xEA});  // NOP at $8000
    fixture.bus.memory[0xFFFE] = 0x78;
    fixture.bus.memory[0xFFFF] = 0x56;
    fixture.bus.irq = true;
    fixture.cpu.registers().p = 0x24;  // I set

    fixture.cpu.step();
    EXPECT_EQ(fixture.cpu.registers().pc, 0x8001);
    EXPECT_EQ(fixture.cpu.cycles(), 2U);

    fixture.cpu.registers().p = 0x20;  // I clear
    fixture.cpu.step();
    EXPECT_EQ(fixture.cpu.registers().pc, 0x5678);
    EXPECT_EQ(fixture.cpu.registers().sp, 0xFA);
    EXPECT_EQ(fixture.cpu.cycles(), 9U);
    EXPECT_NE(fixture.cpu.registers().p & qnemu::NesCpuFlags::interruptDisable, 0);
    EXPECT_EQ(fixture.bus.memory[0x01FB] & 0x10, 0x00);
}

TEST(NesCpuTest, UnofficialImmediateOpcodes)
{
    CpuFixture fixture;

    fixture.program({0x0B, 0x0F});  // ANC #$0F
    fixture.cpu.registers().a = 0xAA;
    fixture.cpu.step();
    EXPECT_EQ(fixture.cpu.registers().a, 0x0A);
    EXPECT_EQ(fixture.cpu.registers().p & qnemu::NesCpuFlags::carry, 0);
    EXPECT_EQ(fixture.cpu.cycles(), 2U);

    fixture.program({0x4B, 0xF0});  // ALR #$F0
    fixture.cpu.registers().a = 0xAA;
    fixture.cpu.step();
    EXPECT_EQ(fixture.cpu.registers().a, 0x50);
    EXPECT_EQ(fixture.cpu.registers().p & qnemu::NesCpuFlags::carry, 0);

    fixture.program({0xCB, 0x05});  // AXS #$05
    fixture.cpu.registers().a = 0x0F;
    fixture.cpu.registers().x = 0x08;
    fixture.cpu.step();
    EXPECT_EQ(fixture.cpu.registers().x, 0x03);
    EXPECT_NE(fixture.cpu.registers().p & qnemu::NesCpuFlags::carry, 0);

    fixture.program({0x8B, 0xFF});  // XAA #$FF
    fixture.cpu.registers().a = 0x12;
    fixture.cpu.registers().x = 0x34;
    fixture.cpu.step();
    EXPECT_EQ(fixture.cpu.registers().a, 0x34);

    fixture.program({0x6B, 0xFF});  // ARR #$FF
    fixture.cpu.registers().a = 0x80;
    fixture.cpu.registers().p = 0x20;
    fixture.cpu.step();
    EXPECT_EQ(fixture.cpu.registers().a, 0x40);
    EXPECT_NE(fixture.cpu.registers().p & qnemu::NesCpuFlags::carry, 0);
    EXPECT_NE(fixture.cpu.registers().p & qnemu::NesCpuFlags::overflow, 0);
}

TEST(NesCpuTest, UnofficialMemoryOps)
{
    CpuFixture fixture;

    fixture.program({0xA3, 0x02});  // LAX ($02,X)
    fixture.cpu.registers().x = 0x10;
    fixture.bus.memory[0x12] = 0x34;
    fixture.bus.memory[0x13] = 0x12;
    fixture.bus.memory[0x1234] = 0x55;
    fixture.cpu.step();
    EXPECT_EQ(fixture.cpu.registers().a, 0x55);
    EXPECT_EQ(fixture.cpu.registers().x, 0x55);
    EXPECT_EQ(fixture.cpu.cycles(), 6U);

    fixture.program({0x87, 0x20});  // SAX $20
    fixture.cpu.registers().a = 0x0F;
    fixture.cpu.registers().x = 0x33;
    fixture.cpu.step();
    EXPECT_EQ(fixture.bus.memory[0x20], 0x03);
    EXPECT_EQ(fixture.cpu.cycles(), 3U);

    fixture.program({0xC7, 0x20});  // DCP $20
    fixture.bus.memory[0x20] = 0x05;
    fixture.cpu.registers().a = 0x05;
    fixture.cpu.step();
    EXPECT_EQ(fixture.bus.memory[0x20], 0x04);
    EXPECT_NE(fixture.cpu.registers().p & qnemu::NesCpuFlags::carry, 0);
    EXPECT_EQ(fixture.cpu.registers().p & qnemu::NesCpuFlags::zero, 0);
    EXPECT_EQ(fixture.cpu.cycles(), 5U);

    fixture.program({0xE7, 0x20});  // ISC $20
    fixture.bus.memory[0x20] = 0x02;
    fixture.cpu.registers().a = 0x05;
    fixture.cpu.step();
    EXPECT_EQ(fixture.bus.memory[0x20], 0x03);
    EXPECT_EQ(fixture.cpu.registers().a, 0x01);
    EXPECT_NE(fixture.cpu.registers().p & qnemu::NesCpuFlags::carry, 0);

    fixture.program({0xBB, 0x00, 0x12});  // LAS $1200,Y
    fixture.cpu.registers().y = 0x34;
    fixture.cpu.registers().sp = 0x0F;
    fixture.bus.memory[0x1234] = 0x0F;
    fixture.cpu.step();
    EXPECT_EQ(fixture.cpu.registers().a, 0x0F);
    EXPECT_EQ(fixture.cpu.registers().x, 0x0F);
    EXPECT_EQ(fixture.cpu.registers().sp, 0x0F);
    EXPECT_EQ(fixture.cpu.cycles(), 4U);
}

TEST(NesCpuTest, UnstableStoresAndJam)
{
    CpuFixture fixture;

    fixture.program({0x9F, 0x00, 0x12});  // SHA $1200,Y
    fixture.cpu.registers().a = 0x0F;
    fixture.cpu.registers().x = 0x0F;
    fixture.cpu.registers().y = 0x34;
    fixture.cpu.step();
    EXPECT_EQ(fixture.bus.memory[0x1234], 0x03);
    EXPECT_EQ(fixture.cpu.cycles(), 5U);

    // Page crossing replaces the target high byte with the stored value.
    fixture.program({0x9F, 0xF0, 0x12});  // SHA $12F0,Y
    fixture.cpu.registers().a = 0x07;
    fixture.cpu.registers().x = 0xFF;
    fixture.cpu.registers().y = 0x20;
    fixture.cpu.step();
    EXPECT_EQ(fixture.bus.memory[0x0310], 0x03);
    EXPECT_EQ(fixture.bus.memory[0x1310], 0x00);

    fixture.program({0x9E, 0x00, 0x12});  // SHX $1200,Y
    fixture.cpu.registers().x = 0x0F;
    fixture.cpu.registers().y = 0x34;
    fixture.cpu.step();
    EXPECT_EQ(fixture.bus.memory[0x1234], 0x03);

    fixture.program({0x9C, 0x00, 0x12});  // SHY $1200,X
    fixture.cpu.registers().y = 0x0F;
    fixture.cpu.registers().x = 0x34;
    fixture.cpu.step();
    EXPECT_EQ(fixture.bus.memory[0x1234], 0x03);

    fixture.program({0x9B, 0x00, 0x12});  // TAS $1200,Y
    fixture.cpu.registers().a = 0x0F;
    fixture.cpu.registers().x = 0x0F;
    fixture.cpu.registers().y = 0x34;
    fixture.cpu.step();
    EXPECT_EQ(fixture.cpu.registers().sp, 0x0F);
    EXPECT_EQ(fixture.bus.memory[0x1234], 0x03);

    fixture.program({0x02});  // KIL
    fixture.cpu.step();
    EXPECT_TRUE(fixture.cpu.isJammed());
    const uint16_t jammedPc = fixture.cpu.registers().pc;
    const uint64_t cycles = fixture.cpu.cycles();
    fixture.cpu.step();
    fixture.cpu.step();
    EXPECT_TRUE(fixture.cpu.isJammed());
    EXPECT_EQ(fixture.cpu.registers().pc, jammedPc);
    EXPECT_EQ(fixture.cpu.cycles(), cycles + 2);
}

}  // namespace qnemuTest
