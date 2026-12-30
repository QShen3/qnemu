# FC (NES) device libraries.  Each hardware block is a separate Qt-free static
# library, mirroring qnemu/gb.  Source lists stay explicit so adding a file is
# a visible build change and CMake IDEs can index it.
function(qnemu_add_fc_library target)
    add_library(${target} STATIC ${ARGN})
    set_target_properties(${target} PROPERTIES
        AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
    target_include_directories(${target} PUBLIC ${PROJECT_SOURCE_DIR})
    target_link_libraries(${target} PRIVATE qnemu_warnings)
endfunction()

# iNES / NES 2.0 header parsing, the library ROM inspector, cartridge image
# loading and the mapper implementations.
qnemu_add_fc_library(fc_cartridge
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/NesHeader.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/NesRomInspector.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/NesCartridge.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/mapper/NesNrom.cpp)

# 2A03 CPU core.
qnemu_add_fc_library(fc_cpu
    ${CMAKE_CURRENT_SOURCE_DIR}/cpu/NesCpu.cpp)

# 2A03 APU register block (full channels land in Phase 2).
qnemu_add_fc_library(fc_apu
    ${CMAKE_CURRENT_SOURCE_DIR}/apu/NesApu.cpp)

# 2C02 / 2C07 PPU and palette tables.
qnemu_add_fc_library(fc_ppu
    ${CMAKE_CURRENT_SOURCE_DIR}/ppu/NesPpu.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ppu/NesPalette.cpp)

# Internal work RAM.
qnemu_add_fc_library(fc_memory
    ${CMAKE_CURRENT_SOURCE_DIR}/memory/NesWorkRam.cpp)

# Standard controller ports.
qnemu_add_fc_library(fc_io
    ${CMAKE_CURRENT_SOURCE_DIR}/io/NesController.cpp)

# CPU address decoding, open bus, OAM DMA and NTSC/PAL dot timing.
qnemu_add_fc_library(fc_mmu
    ${CMAKE_CURRENT_SOURCE_DIR}/mmu/NesMmu.cpp)
target_link_libraries(fc_mmu
    PRIVATE
        fc_apu
        fc_cartridge
        fc_io
        fc_memory
        fc_ppu)

# Complete FC system: Fc facade, SessionHost, platform and region selection.
qnemu_add_fc_library(fc
    ${CMAKE_CURRENT_SOURCE_DIR}/Fc.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/FcPlatform.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/FcRegion.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/FcSessionHost.cpp)
target_link_libraries(fc
    PUBLIC
        qnemu_core
        fc_cartridge
        fc_cpu
        fc_apu
        fc_ppu
        fc_memory
        fc_io
        fc_mmu
    PRIVATE
        save)
