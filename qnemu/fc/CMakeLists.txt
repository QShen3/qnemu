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

# iNES / NES 2.0 header parsing and the library ROM inspector.
qnemu_add_fc_library(fc_cartridge
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/NesHeader.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cartridge/NesRomInspector.cpp)
