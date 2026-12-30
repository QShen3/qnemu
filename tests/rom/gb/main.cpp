/*
 *  Copyright [2022] <qazxdrcssc2006@163.com>
 */

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include <QtGui/QImage>

#include "qnemu/gb/cpu/GbCpu.h"
#include "qnemu/gb/cpu/Registers.h"
#include "qnemu/display/FrameBuffer.h"
#include "qnemu/ui/CameraImage.h"
#include "tests/rom/gb/GbTestSystem.h"

namespace
{

enum class Result
{
    none,
    pass,
    fail,
};

struct RomPatch
{
    std::size_t offset;
    std::vector<uint8_t> bytes;
};

struct ButtonPress
{
    uint64_t startFrame;
    uint64_t endFrame;
    uint8_t buttons;
};

bool parseButtons(const std::string& text, uint8_t& buttons)
{
    buttons = 0;
    std::size_t position = 0;
    while (position <= text.size()) {
        const auto comma = text.find(',', position);
        const std::string name = text.substr(position,
            comma == std::string::npos ? std::string::npos : comma - position);
        if (name == "right") {
            buttons |= 0x01;
        } else if (name == "left") {
            buttons |= 0x02;
        } else if (name == "up") {
            buttons |= 0x04;
        } else if (name == "down") {
            buttons |= 0x08;
        } else if (name == "a") {
            buttons |= 0x10;
        } else if (name == "b") {
            buttons |= 0x20;
        } else if (name == "select") {
            buttons |= 0x40;
        } else if (name == "start") {
            buttons |= 0x80;
        } else {
            return false;
        }
        if (comma == std::string::npos) {
            break;
        }
        position = comma + 1;
    }
    return true;
}

Result textResult(const std::string& output)
{
    const auto failed = output.rfind("Failed");
    const auto passed = output.rfind("Passed");
    if (failed != std::string::npos && (passed == std::string::npos || failed > passed)) {
        return Result::fail;
    }
    if (passed != std::string::npos) {
        return Result::pass;
    }
    return Result::none;
}

Result mooneyeResult(const qnemu::Registers& registers)
{
    const bool passPattern = registers.a == 0x00
        && registers.b == 0x03 && registers.c == 0x05
        && registers.d == 0x08 && registers.e == 0x0D
        && registers.h == 0x15 && registers.l == 0x22;
    if (passPattern) {
        return Result::pass;
    }

    const bool failPattern = registers.b == 0x42 && registers.c == 0x42
        && registers.d == 0x42 && registers.e == 0x42
        && registers.h == 0x42 && registers.l == 0x42;
    if (failPattern) {
        return Result::fail;
    }

    return Result::none;
}

void printUsage(const char* program)
{
    std::cout << "Usage: " << program << " <rom.gb> [options]\n"
              << "  --model dmg|cgb     initial CPU model (default: cgb)\n"
              << "  --max-cycles N      emulated cycle budget (default: 300000000)\n"
              << "  --max-seconds N     wall-clock budget (default: 60)\n"
              << "  --ppu               attach the full PPU (OAM DMA, LY/STAT, VRAM)\n"
              << "  --apu               attach the APU (sound register tests)\n"
              << "  --frames N          run N PPU frames instead of result protocols\n"
              << "  --compare-image P   compare the final frame with a PNG\n"
              << "  --dump-frame P      write the final frame as a binary PPM\n"
              << "  --patch OFF=HEX     patch the ROM image before loading (repeatable)\n"
              << "  --press A-B:BUTTONS hold buttons for frames [A, B) (repeatable)\n"
              << "                      buttons: right,left,up,down,a,b,select,start\n"
              << "  --save-dir DIR      load and save .sav/.rtc files in DIR\n"
              << "  --camera-image P    image shown to Game Boy Camera cartridges\n"
              << "  --boot-model M      post-boot model: dmg0, dmgabc, mgb, sgb, sgb2\n"
              << "  --boot-rom          execute the model's bundled boot ROM\n"
              << "  --verbose           stream serial output as it is produced\n";
}

bool writePpm(const std::string& path, const qnemu::FrameBuffer& frame)
{
    std::ofstream output(path, std::ios::binary);
    if (!output) {
        return false;
    }
    output << "P6\n" << qnemu::FrameBuffer::width << ' ' << qnemu::FrameBuffer::height << "\n255\n";
    for (int y = 0; y < qnemu::FrameBuffer::height; ++y) {
        for (int x = 0; x < qnemu::FrameBuffer::width; ++x) {
            const uint32_t pixel = frame.at(x, y);
            const char rgbData[3] = {
                static_cast<char>((pixel >> 16) & 0xFF),
                static_cast<char>((pixel >> 8) & 0xFF),
                static_cast<char>(pixel & 0xFF),
            };
            output.write(rgbData, sizeof(rgbData));
        }
    }
    return static_cast<bool>(output);
}

int compareWithImage(const std::string& path, const qnemu::FrameBuffer& frame)
{
    QImage reference(QString::fromStdString(path));
    if (reference.isNull()) {
        std::cerr << "Failed to load reference image: " << path << '\n';
        return 2;
    }
    reference = reference.convertToFormat(QImage::Format_RGB32);
    if (reference.width() != qnemu::FrameBuffer::width
        || reference.height() != qnemu::FrameBuffer::height) {
        std::cerr << "Unexpected reference image size: "
                  << reference.width() << 'x' << reference.height() << '\n';
        return 2;
    }

    int differences = 0;
    for (int y = 0; y < qnemu::FrameBuffer::height; ++y) {
        for (int x = 0; x < qnemu::FrameBuffer::width; ++x) {
            const QRgb expected = reference.pixel(x, y);
            const uint32_t actual = frame.at(x, y) & 0x00FFFFFFU;
            const uint32_t wanted = static_cast<uint32_t>(qRed(expected)) << 16
                | static_cast<uint32_t>(qGreen(expected)) << 8
                | static_cast<uint32_t>(qBlue(expected));
            if (actual != wanted) {
                ++differences;
            }
        }
    }

    std::cout << "Frame differences: " << differences << '\n';
    return differences == 0 ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv)
{
    std::string romPath;
    std::string model = "cgb";
    std::string bootModel;
    uint64_t maxCycles = 300000000;
    uint64_t maxSeconds = 60;
    uint64_t frames = 0;
    std::string compareImage;
    std::string dumpFrame;
    std::string saveDirectory;
    std::string cameraImagePath;
    bool enablePpu = false;
    bool enableApu = false;
    bool enableBootRom = false;
    bool verbose = false;
    std::vector<RomPatch> patches;
    std::vector<ButtonPress> buttonPresses;

    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index];
        if (argument == "--model" && index + 1 < argc) {
            model = argv[++index];
        } else if (argument == "--max-cycles" && index + 1 < argc) {
            maxCycles = std::strtoull(argv[++index], nullptr, 10);
        } else if (argument == "--max-seconds" && index + 1 < argc) {
            maxSeconds = std::strtoull(argv[++index], nullptr, 10);
        } else if (argument == "--frames" && index + 1 < argc) {
            frames = std::strtoull(argv[++index], nullptr, 10);
        } else if (argument == "--compare-image" && index + 1 < argc) {
            compareImage = argv[++index];
        } else if (argument == "--dump-frame" && index + 1 < argc) {
            dumpFrame = argv[++index];
        } else if (argument == "--patch" && index + 1 < argc) {
            const std::string specification = argv[++index];
            const auto separator = specification.find('=');
            const std::string hex = separator == std::string::npos
                ? std::string {}
                : specification.substr(separator + 1);
            if (separator == std::string::npos || hex.empty() || hex.size() % 2 != 0) {
                std::cerr << "Invalid patch, expected OFF=HEX: " << specification << '\n';
                return 2;
            }
            RomPatch patch;
            patch.offset = static_cast<std::size_t>(
                std::strtoull(specification.substr(0, separator).c_str(), nullptr, 0));
            for (std::size_t position = 0; position < hex.size(); position += 2) {
                patch.bytes.push_back(static_cast<uint8_t>(
                    std::strtoul(hex.substr(position, 2).c_str(), nullptr, 16)));
            }
            patches.push_back(std::move(patch));
        } else if (argument == "--press" && index + 1 < argc) {
            const std::string specification = argv[++index];
            const auto rangeSeparator = specification.find('-');
            const auto buttonSeparator = specification.find(':');
            if (rangeSeparator == std::string::npos
                || buttonSeparator == std::string::npos
                || rangeSeparator > buttonSeparator) {
                std::cerr << "Invalid press, expected A-B:BUTTONS: " << specification << '\n';
                return 2;
            }
            ButtonPress press;
            press.startFrame = std::strtoull(
                specification.substr(0, rangeSeparator).c_str(), nullptr, 10);
            press.endFrame = std::strtoull(
                specification.substr(rangeSeparator + 1,
                    buttonSeparator - rangeSeparator - 1).c_str(), nullptr, 10);
            if (press.endFrame <= press.startFrame
                || !parseButtons(specification.substr(buttonSeparator + 1), press.buttons)) {
                std::cerr << "Invalid press, expected A-B:BUTTONS: " << specification << '\n';
                return 2;
            }
            buttonPresses.push_back(press);
        } else if (argument == "--save-dir" && index + 1 < argc) {
            saveDirectory = argv[++index];
        } else if (argument == "--camera-image" && index + 1 < argc) {
            cameraImagePath = argv[++index];
        } else if (argument == "--boot-model" && index + 1 < argc) {
            bootModel = argv[++index];
        } else if (argument == "--boot-rom") {
            enableBootRom = true;
        } else if (argument == "--ppu") {
            enablePpu = true;
        } else if (argument == "--apu") {
            enableApu = true;
        } else if (argument == "--verbose") {
            verbose = true;
        } else if (argument == "--help" || argument == "-h") {
            printUsage(argv[0]);
            return 0;
        } else if (argument.rfind("--", 0) == 0) {
            std::cerr << "Unknown option: " << argument << '\n';
            printUsage(argv[0]);
            return 2;
        } else if (romPath.empty()) {
            romPath = argument;
        } else {
            std::cerr << "Unexpected argument: " << argument << '\n';
            return 2;
        }
    }

    if (romPath.empty() || (model != "dmg" && model != "cgb" && model != "sgb")) {
        printUsage(argv[0]);
        return 2;
    }

    qnemuTest::BootModel boot = qnemuTest::BootModel::dmgAbc;
    const bool hasBootModel = !bootModel.empty();
    if (hasBootModel) {
        if (model != "dmg") {
            std::cerr << "--boot-model requires --model dmg\n";
            return 2;
        }
        if (bootModel == "dmg0") {
            boot = qnemuTest::BootModel::dmg0;
        } else if (bootModel == "dmgabc") {
            boot = qnemuTest::BootModel::dmgAbc;
        } else if (bootModel == "mgb") {
            boot = qnemuTest::BootModel::mgb;
        } else if (bootModel == "sgb") {
            boot = qnemuTest::BootModel::sgb;
        } else if (bootModel == "sgb2") {
            boot = qnemuTest::BootModel::sgb2;
        } else {
            std::cerr << "Unknown boot model: " << bootModel << '\n';
            return 2;
        }
    }

    if (hasBootModel && enableBootRom) {
        std::cerr << "--boot-rom and --boot-model are mutually exclusive\n";
        return 2;
    }


    const bool frameMode = frames > 0 || !compareImage.empty() || !dumpFrame.empty();
    const bool attachPpu = frameMode || enablePpu || enableBootRom;
    if (frameMode && frames == 0) {
        frames = 10;
    }

    qnemuTest::GbTestSystem system;
    if (!cameraImagePath.empty()) {
        const QImage cameraImage(QString::fromStdString(cameraImagePath));
        if (cameraImage.isNull()) {
            std::cerr << "Failed to load camera image: " << cameraImagePath << '\n';
            return 2;
        }
        system.setCameraImage(qnemu::cameraPixelsFromImage(cameraImage));
    }
    if (enableBootRom) {
        system.enableBootRom(model == "cgb", model == "sgb");
    }
    bool loaded = false;
    if (patches.empty()) {
        loaded = system.loadRom(romPath, model == "cgb", attachPpu, enableApu,
            model == "sgb");
    } else {
        std::ifstream input(romPath, std::ios::binary | std::ios::ate);
        if (!input) {
            std::cerr << "Failed to load ROM: " << romPath << '\n';
            return 2;
        }
        const std::streamsize size = input.tellg();
        if (size < 0) {
            std::cerr << "Failed to load ROM: " << romPath << '\n';
            return 2;
        }
        input.seekg(0, std::ios::beg);
        std::vector<uint8_t> romData(static_cast<std::size_t>(size));
        input.read(reinterpret_cast<char*>(romData.data()), size);
        if (!input) {
            std::cerr << "Failed to load ROM: " << romPath << '\n';
            return 2;
        }
        for (const auto& patch : patches) {
            if (patch.offset + patch.bytes.size() > romData.size()) {
                std::cerr << "Patch is outside the ROM image\n";
                return 2;
            }
            std::copy(patch.bytes.begin(), patch.bytes.end(),
                romData.begin() + static_cast<std::ptrdiff_t>(patch.offset));
        }
        loaded = system.loadRomData(romData, model == "cgb", attachPpu, enableApu,
            model == "sgb");
    }
    if (!loaded) {
        std::cerr << "Failed to load ROM: " << romPath << '\n';
        return 2;
    }
    if (!saveDirectory.empty()) {
        system.loadSaves(saveDirectory, romPath);
    }

    if (hasBootModel) {
        system.applyBootState(boot);
    }

    qnemu::GbCpu cpu(system);
    if (enableBootRom) {
        auto& registers = cpu.registers();
        registers.pc = 0x0000;
        registers.sp = 0xFFFE;
    }
    if (model == "dmg" && !enableBootRom) {
        auto& registers = cpu.registers();
        registers.a = 0x01;
        registers.f = 0xB0;
        registers.b = 0x00;
        registers.c = 0x13;
        registers.d = 0x00;
        registers.e = 0xD8;
        registers.h = 0x01;
        registers.l = 0x4D;
        if (hasBootModel) {
            switch (boot) {
            case qnemuTest::BootModel::dmg0:
                registers.a = 0x01;
                registers.f = 0x00;
                registers.b = 0xFF;
                registers.c = 0x13;
                registers.d = 0x00;
                registers.e = 0xC1;
                registers.h = 0x84;
                registers.l = 0x03;
                break;
            case qnemuTest::BootModel::dmgAbc:
                break;
            case qnemuTest::BootModel::mgb:
                registers.a = 0xFF;
                break;
            case qnemuTest::BootModel::sgb:
                registers.a = 0x01;
                registers.f = 0x00;
                registers.b = 0x00;
                registers.c = 0x14;
                registers.d = 0x00;
                registers.e = 0x00;
                registers.h = 0xC0;
                registers.l = 0x60;
                break;
            case qnemuTest::BootModel::sgb2:
                registers.a = 0xFF;
                registers.f = 0x00;
                registers.b = 0x00;
                registers.c = 0x14;
                registers.d = 0x00;
                registers.e = 0x00;
                registers.h = 0xC0;
                registers.l = 0x60;
                break;
            }
        }
        registers.sp = 0xFFFE;
        registers.pc = 0x0100;
    }

    std::cout << "ROM: " << romPath << '\n';
    std::cout << "Model: " << model << '\n';

    const auto start = std::chrono::steady_clock::now();
    uint64_t steps = 0;

    auto persistSaves = [&]() {
        if (!saveDirectory.empty()) {
            system.saveSaves(saveDirectory, romPath);
        }
    };

    if (frameMode) {
        while (system.frameCount() < frames && cpu.cycles() < maxCycles) {
            uint8_t buttons = 0;
            const uint64_t frame = system.frameCount();
            for (const auto& press : buttonPresses) {
                if (frame >= press.startFrame && frame < press.endFrame) {
                    buttons = static_cast<uint8_t>(buttons | press.buttons);
                }
            }
            system.setButtons(buttons);
            cpu.step();
            ++steps;
            if ((steps & 0xFFFFF) == 0) {
                const auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
                    std::chrono::steady_clock::now() - start).count();
                if (static_cast<uint64_t>(elapsed) >= maxSeconds) {
                    break;
                }
            }
        }

        if (system.frameCount() < frames) {
            persistSaves();
            std::cout << "Rendered frames: " << system.frameCount() << '\n';
            std::cout << "Cycles: " << cpu.cycles() << '\n';
            std::cout << "TIMEOUT / UNKNOWN\n";
            return 2;
        }

        const qnemu::FrameBuffer* frame = system.frameBuffer();
        if (frame == nullptr) {
            std::cerr << "PPU did not produce a framebuffer\n";
            return 2;
        }

        if (!dumpFrame.empty() && !writePpm(dumpFrame, *frame)) {
            std::cerr << "Failed to write frame: " << dumpFrame << '\n';
            return 2;
        }

        int comparison = 0;
        if (!compareImage.empty()) {
            comparison = compareWithImage(compareImage, *frame);
        }

        persistSaves();
        std::cout << "Rendered frames: " << system.frameCount() << '\n';
        std::cout << "Cycles: " << cpu.cycles() << '\n';
        if (comparison == 2) {
            return 2;
        }
        if (comparison == 0) {
            std::cout << "PASS\n";
            return 0;
        }
        std::cout << "FAIL\n";
        return 1;
    }

    std::size_t printedSerial = 0;
    Result result = Result::none;
    std::array<uint16_t, 32> recentPc{};
    std::array<uint8_t, 32> recentOpcode{};
    std::size_t recentIndex = 0;

    while (cpu.cycles() < maxCycles) {
        const uint16_t pc = cpu.registers().pc;
        const uint8_t opcode = system.read(pc);
        recentPc.at(recentIndex) = pc;
        recentOpcode.at(recentIndex) = opcode;
        recentIndex = (recentIndex + 1) % recentPc.size();

        cpu.step();
        ++steps;

        if (opcode == 0x40) {  // LD B, B: Mooneye's debug breakpoint
            result = mooneyeResult(cpu.registers());
            if (result != Result::none) {
                break;
            }
        }

        if ((steps & 0xFF) == 0) {
            result = textResult(system.serialOutput());
            if (result == Result::none) {
                result = textResult(system.screenText());
            }
            if (result != Result::none) {
                break;
            }
        }

        if (verbose && system.serialOutput().size() > printedSerial) {
            std::cout.write(system.serialOutput().data() + printedSerial,
                static_cast<std::streamsize>(system.serialOutput().size() - printedSerial));
            std::cout.flush();
            printedSerial = system.serialOutput().size();
        }

        if ((steps & 0xFFFFF) == 0) {
            const auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
                std::chrono::steady_clock::now() - start).count();
            if (static_cast<uint64_t>(elapsed) >= maxSeconds) {
                break;
            }
        }
    }

    if (result == Result::none) {
        result = textResult(system.serialOutput());
    }
    if (result == Result::none) {
        result = textResult(system.screenText());
    }

    if (result != Result::pass) {
        const std::string screen = system.screenText();
        if (!screen.empty()) {
            std::cout << "--- screen ---\n" << screen
                      << "--------------\n";
        }
    }

    if (result == Result::none) {
        std::cout << "--- last instructions ---\n";
        for (std::size_t index = 0; index < recentPc.size(); ++index) {
            const std::size_t position = (recentIndex + index) % recentPc.size();
            std::cout << "0x" << std::hex << recentPc.at(position)
                      << ": 0x" << static_cast<int>(recentOpcode.at(position))
                      << std::dec << '\n';
        }
        std::cout << "-------------------------\n";
    }

    if (!verbose && !system.serialOutput().empty()) {
        std::cout << "--- serial ---\n" << system.serialOutput();
        if (system.serialOutput().back() != '\n') {
            std::cout << '\n';
        }
        std::cout << "--------------\n";
    }

    const auto& registers = cpu.registers();
    std::cout << "Cycles: " << cpu.cycles() << '\n';
    std::cout << "Instructions: " << steps << '\n';
    std::cout << "PC: 0x" << std::hex << registers.pc << std::dec << '\n';
    std::cout << "Registers: AF=0x" << std::hex << registers.af()
              << " BC=0x" << registers.bc()
              << " DE=0x" << registers.de()
              << " HL=0x" << registers.hl()
              << " SP=0x" << registers.sp << std::dec << '\n';
    if (cpu.invalidOpcodeCount() != 0) {
        std::cout << "Invalid opcodes: " << cpu.invalidOpcodeCount() << '\n';
    }

    persistSaves();
    if (result == Result::pass) {
        std::cout << "PASS\n";
        return 0;
    }
    if (result == Result::fail) {
        std::cout << "FAIL\n";
        return 1;
    }

    std::cout << "TIMEOUT / UNKNOWN\n";
    return 2;
}
