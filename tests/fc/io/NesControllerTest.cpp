/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <array>
#include <cstdint>

#include <gtest/gtest.h>

#include "qnemu/fc/io/NesController.h"

namespace qnemuTest
{

TEST(NesControllerTest, ShiftsButtonsInStandardOrder)
{
    qnemu::NesController controller;
    controller.writeStrobe(0x01);
    controller.writeStrobe(0x00);

    // All buttons pressed gives eight 1 bits, then 1s forever.
    for (qnemu::InputButton button : {qnemu::InputButton::a, qnemu::InputButton::b,
             qnemu::InputButton::select, qnemu::InputButton::start,
             qnemu::InputButton::up, qnemu::InputButton::down,
             qnemu::InputButton::left, qnemu::InputButton::right}) {
        controller.setButtonState(button, true);
    }
    for (int index = 0; index < 10; ++index) {
        EXPECT_EQ(controller.read(), 1);
    }

    controller.reset();
    EXPECT_EQ(controller.read(), 0);

    // A alone is bit 0, right alone is bit 7.
    controller.setButtonState(qnemu::InputButton::a, true);
    controller.writeStrobe(0x01);
    controller.writeStrobe(0x00);
    EXPECT_EQ(controller.read(), 1);
    for (int index = 0; index < 7; ++index) {
        EXPECT_EQ(controller.read(), 0);
    }
    EXPECT_EQ(controller.read(), 1);

    controller.reset();
    controller.setButtonState(qnemu::InputButton::right, true);
    controller.writeStrobe(0x01);
    controller.writeStrobe(0x00);
    std::array<uint8_t, 8> bits {};
    for (uint8_t& bit : bits) {
        bit = controller.read();
    }
    EXPECT_EQ(bits, (std::array<uint8_t, 8> {0, 0, 0, 0, 0, 0, 0, 1}));
}

TEST(NesControllerTest, StrobeReloadsAndIgnoresUnsupportedButtons)
{
    qnemu::NesController controller;
    controller.setButtonState(qnemu::InputButton::b, true);
    controller.setButtonState(qnemu::InputButton::l, true);
    controller.setButtonState(qnemu::InputButton::x, true);

    // Strobe high keeps returning A (not pressed) without advancing.
    controller.writeStrobe(0x01);
    for (int index = 0; index < 4; ++index) {
        EXPECT_EQ(controller.read(), 0);
    }
    controller.writeStrobe(0x00);
    EXPECT_EQ(controller.read(), 0);  // A
    EXPECT_EQ(controller.read(), 1);  // B
    for (int index = 0; index < 6; ++index) {
        EXPECT_EQ(controller.read(), 0);
    }
    EXPECT_EQ(controller.read(), 1);  // 9th read is 1 again

    // Re-strobing rewinds the shift register.
    controller.writeStrobe(0x01);
    controller.writeStrobe(0x00);
    EXPECT_EQ(controller.read(), 0);
    EXPECT_EQ(controller.read(), 1);

    controller.setButtonState(qnemu::InputButton::b, false);
    controller.writeStrobe(0x01);
    controller.writeStrobe(0x00);
    EXPECT_EQ(controller.read(), 0);
    EXPECT_EQ(controller.read(), 0);
}

}  // namespace qnemuTest
