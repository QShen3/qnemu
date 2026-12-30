/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "qnemu/fc/FcPlatform.h"
#include "qnemu/fc/FcRegion.h"
#include "qnemu/fc/cartridge/NesCartridge.h"
#include "qnemu/fc/cpu/NesCpu.h"
#include "qnemu/fc/ppu/NesPpu.h"

namespace
{

void printUsage(const char* program)
{
    std::cout << "Usage: " << program << " <rom.nes> [options]\n"
              << "  --region ntsc|pal    override the timing region\n"
              << "  --frames N           run N PPU frames and exit\n"
              << "  --dump-frame PATH    write the final frame as a binary PPM\n"
              << "  --nestest-log PATH   trace instructions against a nestest.log file\n"
              << "  --max-cycles N       cycle budget for frame / free runs\n"
              << "  --max-instructions N instruction budget for free runs\n"
              << "  --verbose            print each cur instruction in nestest mode\n";
}

bool writePpm(const std::string& path, const qnemu::FcFrameBuffer& frame)
{
    std::ofstream output(path, std::ios::binary);
    if (!output) {
        return false;
    }
    output << "P6\n" << qnemu::FcFrameBuffer::width << ' '
           << qnemu::FcFrameBuffer::height << "\n255\n";
    for (int y = 0; y < qnemu::FcFrameBuffer::height; ++y) {
        for (int x = 0; x < qnemu::FcFrameBuffer::width; ++x) {
            const uint32_t pixel = frame.at(x, y);
            const char rgb[3] = {
                static_cast<char>((pixel >> 16) & 0xFFU),
                static_cast<char>((pixel >> 8) & 0xFFU),
                static_cast<char>(pixel & 0xFFU),
            };
            output.write(rgb, sizeof(rgb));
        }
    }
    return static_cast<bool>(output);
}

struct ExpectedState
{
    uint16_t pc = 0;
    uint8_t a = 0;
    uint8_t x = 0;
    uint8_t y = 0;
    uint8_t p = 0;
    uint8_t sp = 0;
    uint64_t cycles = 0;
};

bool parseHex(const std::string& text, std::size_t offset, std::size_t length,
    uint64_t& value)
{
    if (offset + length > text.size()) {
        return false;
    }
    uint64_t result = 0;
    for (std::size_t index = 0; index < length; ++index) {
        const char character = text[offset + index];
        uint64_t digit = 0;
        if (character >= '0' && character <= '9') {
            digit = static_cast<uint64_t>(character - '0');
        } else if (character >= 'A' && character <= 'F') {
            digit = static_cast<uint64_t>(character - 'A' + 10);
        } else if (character >= 'a' && character <= 'f') {
            digit = static_cast<uint64_t>(character - 'a' + 10);
        } else {
            return false;
        }
        result = (result << 4) | digit;
    }
    value = result;
    return true;
}

bool findValue(const std::string& line, const std::string& key, uint64_t& value)
{
    const std::size_t position = line.find(key);
    if (position == std::string::npos) {
        return false;
    }
    const std::size_t start = position + key.size();
    std::size_t length = 0;
    while (start + length < line.size() && length < 8) {
        const char character = line[start + length];
        const bool hexDigit = (character >= '0' && character <= '9')
            || (character >= 'A' && character <= 'F')
            || (character >= 'a' && character <= 'f');
        if (!hexDigit) {
            break;
        }
        ++length;
    }
    if (length == 0) {
        return false;
    }
    return parseHex(line, start, length, value);
}

bool parseNestestLine(const std::string& line, ExpectedState& state)
{
    uint64_t value = 0;
    if (!parseHex(line, 0, 4, value)) {
        return false;
    }
    state.pc = static_cast<uint16_t>(value);
    if (!findValue(line, " A:", value)) {
        return false;
    }
    state.a = static_cast<uint8_t>(value);
    if (!findValue(line, " X:", value)) {
        return false;
    }
    state.x = static_cast<uint8_t>(value);
    if (!findValue(line, " Y:", value)) {
        return false;
    }
    state.y = static_cast<uint8_t>(value);
    if (!findValue(line, " P:", value)) {
        return false;
    }
    state.p = static_cast<uint8_t>(value);
    if (!findValue(line, " SP:", value)) {
        return false;
    }
    state.sp = static_cast<uint8_t>(value);
    const std::size_t cyclePosition = line.find(" CYC:");
    if (cyclePosition == std::string::npos) {
        return false;
    }
    std::size_t cycleStart = cyclePosition + 5;
    while (cycleStart < line.size() && line[cycleStart] == ' ') {
        ++cycleStart;
    }
    std::size_t cycleLength = 0;
    while (cycleStart + cycleLength < line.size()
        && line[cycleStart + cycleLength] >= '0'
        && line[cycleStart + cycleLength] <= '9') {
        ++cycleLength;
    }
    if (cycleLength == 0) {
        return false;
    }
    state.cycles = std::strtoull(
        line.substr(cycleStart, cycleLength).c_str(), nullptr, 10);
    return true;
}

int runNestest(qnemu::FcPlatform& platform, const std::string& logPath, bool verbose)
{
    std::ifstream log(logPath);
    if (!log.is_open()) {
        std::cerr << "Cannot open nestest log: " << logPath << '\n';
        return 2;
    }
    auto& cpu = platform.cpu();
    auto& registers = cpu.registers();
    registers.a = 0;
    registers.x = 0;
    registers.y = 0;
    registers.p = 0x24;
    registers.sp = 0xFD;
    registers.pc = 0xC000;

    std::string line;
    uint64_t lineNumber = 0;
    while (std::getline(log, line)) {
        if (line.empty()) {
            continue;
        }
        ++lineNumber;
        ExpectedState expected;
        if (!parseNestestLine(line, expected)) {
            std::cerr << "Cannot parse nestest log line " << lineNumber << ": "
                      << line << '\n';
            return 2;
        }
        const qnemu::NesCpuRegisters& actual = cpu.registers();
        const bool match = actual.pc == expected.pc && actual.a == expected.a
            && actual.x == expected.x && actual.y == expected.y
            && actual.p == expected.p && actual.sp == expected.sp
            && cpu.cycles() == expected.cycles;
        if (!match) {
            std::cerr << "Mismatch at line " << lineNumber << '\n'
                      << "  expected: " << line << '\n'
                      << "  parsed:   PC=" << std::hex << expected.pc
                      << " A=" << std::setw(2) << static_cast<unsigned>(expected.a)
                      << " X=" << std::setw(2) << static_cast<unsigned>(expected.x)
                      << " Y=" << std::setw(2) << static_cast<unsigned>(expected.y)
                      << " P=" << std::setw(2) << static_cast<unsigned>(expected.p)
                      << " SP=" << std::setw(2) << static_cast<unsigned>(expected.sp)
                      << " CYC=" << std::dec << expected.cycles << '\n'
                      << "  actual:   PC=" << std::hex << std::setw(4)
                      << std::setfill('0') << actual.pc
                      << " A=" << std::setw(2) << static_cast<unsigned>(actual.a)
                      << " X=" << std::setw(2) << static_cast<unsigned>(actual.x)
                      << " Y=" << std::setw(2) << static_cast<unsigned>(actual.y)
                      << " P=" << std::setw(2) << static_cast<unsigned>(actual.p)
                      << " SP=" << std::setw(2) << static_cast<unsigned>(actual.sp)
                      << " CYC=" << std::dec << cpu.cycles() << '\n';
            return 1;
        }
        if (verbose) {
            std::cout << line << '\n';
        }
        cpu.step();
    }
    std::cout << "nestest: " << lineNumber << " instructions matched\n";
    return 0;
}

}  // namespace

int main(int argc, char** argv)
{
    std::string romPath;
    std::string regionName;
    std::string dumpFramePath;
    std::string nestestLogPath;
    uint64_t frames = 0;
    uint64_t maxCycles = 100000000;
    uint64_t maxInstructions = 10000000;
    bool verbose = false;

    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index];
        if (argument == "--region" && index + 1 < argc) {
            regionName = argv[++index];
        } else if (argument == "--frames" && index + 1 < argc) {
            frames = std::strtoull(argv[++index], nullptr, 10);
        } else if (argument == "--dump-frame" && index + 1 < argc) {
            dumpFramePath = argv[++index];
        } else if (argument == "--nestest-log" && index + 1 < argc) {
            nestestLogPath = argv[++index];
        } else if (argument == "--max-cycles" && index + 1 < argc) {
            maxCycles = std::strtoull(argv[++index], nullptr, 10);
        } else if (argument == "--max-instructions" && index + 1 < argc) {
            maxInstructions = std::strtoull(argv[++index], nullptr, 10);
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

    if (romPath.empty()) {
        printUsage(argv[0]);
        return 2;
    }

    auto cartridge = std::make_shared<qnemu::NesCartridge>();
    try {
        cartridge->load(romPath);
    } catch (const std::exception& error) {
        std::cerr << "Failed to load ROM: " << error.what() << '\n';
        return 2;
    }

    qnemu::FcRegion region = qnemu::resolveFcRegion(cartridge->header());
    if (!regionName.empty()) {
        const auto parsed = qnemu::fcRegionFromString(regionName);
        if (!parsed) {
            std::cerr << "Unknown region: " << regionName << '\n';
            return 2;
        }
        region = *parsed;
    }

    qnemu::FcPlatform platform(region, cartridge, nullptr, nullptr, nullptr);
    platform.reset();

    if (!nestestLogPath.empty()) {
        return runNestest(platform, nestestLogPath, verbose);
    }

    auto& cpu = platform.cpu();
    if (frames > 0) {
        while (platform.frameCount() < frames && cpu.cycles() < maxCycles) {
            cpu.step();
        }
        if (platform.frameCount() < frames) {
            std::cout << "Rendered frames: " << platform.frameCount() << '\n';
            std::cout << "TIMEOUT\n";
            return 2;
        }
        if (!dumpFramePath.empty()
            && !writePpm(dumpFramePath, platform.frameBuffer())) {
            std::cerr << "Failed to write frame: " << dumpFramePath << '\n';
            return 2;
        }
        std::cout << "Rendered frames: " << platform.frameCount() << '\n';
        std::cout << "Cycles: " << cpu.cycles() << '\n';
        return 0;
    }

    uint64_t instructions = 0;
    while (instructions < maxInstructions && cpu.cycles() < maxCycles) {
        cpu.step();
        ++instructions;
    }
    std::cout << "Instructions: " << instructions << '\n';
    std::cout << "Cycles: " << cpu.cycles() << '\n';
    std::cout << "PC: 0x" << std::hex << cpu.registers().pc << std::dec << '\n';
    return 0;
}
