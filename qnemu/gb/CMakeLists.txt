# Each hardware block is a separate Qt-free static library.  Keeping them
# apart lets the unit tests and the headless ROM runner link only the devices
# they exercise; the `gb` library at the end assembles the complete system.
function(qnemu_add_gb_library target)
    add_library(${target} STATIC ${ARGN})
    set_target_properties(${target} PROPERTIES
        AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
    target_include_directories(${target} PUBLIC ${PROJECT_SOURCE_DIR})
    target_link_libraries(${target} PRIVATE qnemu_warnings)
endfunction()

# Embeds a boot ROM binary into a generated C++ source at configure time.
function(qnemu_embed_boot_rom output_name bytes_variable binary template)
    if(NOT EXISTS "${binary}")
        message(FATAL_ERROR "Missing boot ROM: ${binary}")
    endif()
    file(READ "${binary}" _rom_hex HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1, " _rom_bytes "${_rom_hex}")
    set(${bytes_variable} "${_rom_bytes}")
    configure_file("${template}"
        "${CMAKE_CURRENT_BINARY_DIR}/${output_name}" @ONLY)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${binary}")
endfunction()

# Bundled QNEMU CGB boot ROM.  The binary is committed under third_party and
# embedded here at configure time, so the normal build does not need RGBDS.
qnemu_embed_boot_rom(GbCgbBootRom.cpp QNEMU_CGB_BOOT_ROM_BYTES
    "${PROJECT_SOURCE_DIR}/third_party/sameboy/bootroms/cgb_boot.bin"
    "${CMAKE_CURRENT_SOURCE_DIR}/boot/GbCgbBootRom.cpp.in")

# Bootix DMG boot ROM (CC0).
qnemu_embed_boot_rom(GbDmgBootRom.cpp QNEMU_DMG_BOOT_ROM_BYTES
    "${PROJECT_SOURCE_DIR}/third_party/bootix/bootroms/dmg_boot.bin"
    "${CMAKE_CURRENT_SOURCE_DIR}/boot/GbDmgBootRom.cpp.in")

# Clean-room SGB boot ROM (MIT).
qnemu_embed_boot_rom(GbSgbBootRom.cpp QNEMU_SGB_BOOT_ROM_BYTES
    "${PROJECT_SOURCE_DIR}/third_party/sgb-boot/bootroms/sgb_boot.bin"
    "${CMAKE_CURRENT_SOURCE_DIR}/boot/GbSgbBootRom.cpp.in")

qnemu_add_gb_library(gb_bootrom
    "${CMAKE_CURRENT_BINARY_DIR}/GbCgbBootRom.cpp"
    "${CMAKE_CURRENT_BINARY_DIR}/GbDmgBootRom.cpp"
    "${CMAKE_CURRENT_BINARY_DIR}/GbSgbBootRom.cpp")

# SM83 CPU core.
qnemu_add_gb_library(gb_cpu
    ${CMAKE_CURRENT_SOURCE_DIR}/cpu/GbCpu.cpp)

# Interrupt controller (IF/IE, priority, edge/latch handling).
qnemu_add_gb_library(gb_interrupt
    ${CMAKE_CURRENT_SOURCE_DIR}/interrupt/GbInterruptHandler.cpp)

# PPU: dot clock, VRAM/OAM/palette memory, pixel FIFO and the reference
# scanline renderer.
qnemu_add_gb_library(gb_ppu
    ${CMAKE_CURRENT_SOURCE_DIR}/gpu/CgbPpu.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gpu/CgbPpuVideo.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gpu/DmgPpu.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gpu/DmgPpuVideo.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gpu/GbPpu.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gpu/PpuFifo.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gpu/PpuMemory.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gpu/PpuRenderer.cpp)

# Super Game Boy command receiver, palette and attribute state.
qnemu_add_gb_library(gb_sgb
    ${CMAKE_CURRENT_SOURCE_DIR}/sgb/GbSgb.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/sgb/SgbVideo.cpp)

# APU and its four channels.
qnemu_add_gb_library(gb_apu
    ${CMAKE_CURRENT_SOURCE_DIR}/apu/GbApu.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/apu/GbChannel1.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/apu/GbChannel2.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/apu/GbChannel3.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/apu/GbChannel4.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/apu/GbLengthTimer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/apu/GbVolumeEnvelope.cpp)

# DIV/TIMA timer.
qnemu_add_gb_library(gb_timer
    ${CMAKE_CURRENT_SOURCE_DIR}/timer/GbTimer.cpp)

# Cartridge header parsing and the MBC implementations.
set(CARTRIDGE_MBC_SRCS
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/mbc/GbAccelerometerState.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/mbc/GbCamera.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/mbc/GbCameraState.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/mbc/GbCircuitMbc.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/mbc/GbHuc1.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/mbc/GbHuc3.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/mbc/GbHuc3Speaker.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/mbc/GbM161.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/mbc/GbMbc1.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/mbc/GbMbc1M.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/mbc/GbMbc2.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/mbc/GbMbc3.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/mbc/GbMbc30.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/mbc/GbMbc5.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/mbc/GbMbc6.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/mbc/GbMbc7.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/mbc/GbMbcFactory.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/mbc/GbMmm01.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/mbc/GbTama5.cpp)
qnemu_add_gb_library(gb_cartridge
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/GbCartridge.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/GbRomInspector.cpp
    ${CARTRIDGE_MBC_SRCS})

# Internal RAM.
qnemu_add_gb_library(gb_memory
    ${CMAKE_CURRENT_SOURCE_DIR}/memory/CgbWorkRam.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/memory/DmgWorkRam.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/memory/GbHighRam.cpp)

# FF00 joypad matrix.
qnemu_add_gb_library(gb_joypad
    ${CMAKE_CURRENT_SOURCE_DIR}/joypad/GbJoypad.cpp)

# Game Boy Color infrared port and local IR pair.
qnemu_add_gb_library(gb_infrared
    ${CMAKE_CURRENT_SOURCE_DIR}/infrared/GbInfrared.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/infrared/GbLocalInfraredLink.cpp)

# Serial port (SB/SC) and the local link transport.
qnemu_add_gb_library(gb_serial
    ${CMAKE_CURRENT_SOURCE_DIR}/serial/GbFourPlayerAdapter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/serial/GbLocalSerialLink.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/serial/GbSerial.cpp)
target_link_libraries(gb_serial
    PRIVATE
        gb_interrupt)

# Bus address decoding and the CPU bus adapter.
qnemu_add_gb_library(gb_mmu
    ${CMAKE_CURRENT_SOURCE_DIR}/mmu/CgbMmu.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mmu/DmgMmu.cpp)
target_link_libraries(gb_mmu
    PRIVATE
        gb_apu
        gb_infrared
        gb_joypad
        gb_memory
        gb_serial
        gb_timer)

# Complete GB system: owns the CPU/MMU/PPU/APU/timer/joypad/cartridge.  The
# host display, audio sink and input backend are injected by the executable,
# so this library stays independent of Qt Widgets/Multimedia (only the save
# service pulls in Qt Core).
qnemu_add_gb_library(gb
    ${CMAKE_CURRENT_SOURCE_DIR}/Gb.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/GbSessionHost.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/LaunchPolicy.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/CgbPlatform.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/DmgPlatform.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/PlatformFactory.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/SgbPlatform.cpp)
target_link_libraries(gb
    PUBLIC
        qnemu_core
        gb_bootrom
        gb_cpu
        gb_interrupt
        gb_infrared
        gb_ppu
        gb_apu
        gb_timer
        gb_cartridge
        gb_memory
        gb_joypad
        gb_mmu
        gb_serial
        gb_sgb
    PRIVATE
        save)
