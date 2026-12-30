# Explicit source lists keep the test target predictable when files are added
# or removed (no configure-time globbing) and make CMake IDEs show the tests.
set(GB_TEST_SRCS
    gb/apu/GbApuTest.cpp
    gb/apu/GbChannel1Test.cpp
    gb/apu/GbChannel2Test.cpp
    gb/apu/GbChannel3Test.cpp
    gb/apu/GbChannel4Test.cpp
    gb/cartridge/GbCartridgeTest.cpp
    gb/cartridge/mbc/GbCameraTest.cpp
    gb/cartridge/mbc/GbCircuitMbcTest.cpp
    gb/cartridge/mbc/GbHuc1Test.cpp
    gb/cartridge/mbc/GbHuc3SpeakerTest.cpp
    gb/cartridge/mbc/GbHuc3Test.cpp
    gb/cartridge/mbc/GbM161Test.cpp
    gb/cartridge/mbc/GbMbc1Test.cpp
    gb/cartridge/mbc/GbMbc2Test.cpp
    gb/cartridge/mbc/GbMbc3Test.cpp
    gb/cartridge/mbc/GbMbc5Test.cpp
    gb/cartridge/mbc/GbMbc6Test.cpp
    gb/cartridge/mbc/GbMbc7Test.cpp
    gb/cartridge/mbc/GbMbcFactoryTest.cpp
    gb/cartridge/mbc/GbMmm01Test.cpp
    gb/cartridge/mbc/GbTama5Test.cpp
    gb/cpu/GbCpuTest.cpp
    gb/gpu/GbPpuTest.cpp
    gb/gpu/PpuMemoryTest.cpp
    gb/gpu/PpuRendererTest.cpp
    gb/infrared/GbInfraredLinkTest.cpp
    gb/infrared/GbInfraredTest.cpp
    gb/interrupt/GbInterruptHandlerTest.cpp
    gb/joypad/GbJoypadTest.cpp
    gb/memory/GbHighRamTest.cpp
    gb/memory/GbWorkRamTest.cpp
    gb/mmu/GbCpuBusTest.cpp
    gb/mmu/GbMmuTest.cpp
    gb/serial/GbFourPlayerAdapterTest.cpp
    gb/serial/GbFourPlayerLinkTest.cpp
    gb/serial/GbLinkTest.cpp
    gb/serial/GbSerialTest.cpp
    gb/sgb/GbSgbTest.cpp
    gb/system/GbSessionHostTest.cpp
    gb/system/GbTest.cpp
    gb/timer/GbTimerTest.cpp)

set(CORE_TEST_SRCS
    core/CompositeRomInspectorTest.cpp
    core/CompositeSessionHostTest.cpp
    core/EmulationLoopTest.cpp)

set(FC_TEST_SRCS
    fc/cartridge/NesCartridgeTest.cpp
    fc/cartridge/NesRomInspectorTest.cpp
    fc/cpu/NesCpuTest.cpp
    fc/io/NesControllerTest.cpp
    fc/mmu/NesMmuTest.cpp
    fc/ppu/NesPpuTest.cpp
    fc/system/FcRegionTest.cpp
    fc/system/FcSessionHostTest.cpp
    fc/system/FcTest.cpp)

set(HOST_TEST_SRCS
    save/SaveManagerTest.cpp
    ui/AppSettingsTest.cpp
    ui/CameraImageTest.cpp
    ui/GameLibraryTest.cpp
    ui/LaunchPolicyTest.cpp
    ui/RomArchiveTest.cpp
    ui/RomDatabaseTest.cpp
    ui/RomInspectorTest.cpp
    ui/SavePathsTest.cpp
    ui/SaveSlotServiceTest.cpp
    ui/SystemCameraTest.cpp)

add_executable(
    qnemu_test
    ${GB_TEST_SRCS}
    ${CORE_TEST_SRCS}
    ${FC_TEST_SRCS}
    ${HOST_TEST_SRCS})
set_target_properties(qnemu_test PROPERTIES
    AUTOMOC ON AUTOUIC OFF AUTORCC OFF)
target_include_directories(qnemu_test PRIVATE ${PROJECT_SOURCE_DIR})
target_compile_definitions(qnemu_test PRIVATE
    QNEMU_ROMDB_PATH="${PROJECT_SOURCE_DIR}/qnemu/data/romdb.json"
    QNEMU_FOUR_PLAYER_TEST_ROM="${PROJECT_SOURCE_DIR}/tests/rom/gb/four_player/four_player_test.gb"
    QNEMU_IR_SENDER_ROM="${PROJECT_SOURCE_DIR}/tests/rom/gb/infrared/ir_sender.gb"
    QNEMU_IR_RECEIVER_ROM="${PROJECT_SOURCE_DIR}/tests/rom/gb/infrared/ir_receiver.gb")
target_link_libraries(
    qnemu_test
    PRIVATE
        qnemu_warnings
        qnemu_ui
        GTest::gmock_main)

include(GoogleTest)
gtest_discover_tests(qnemu_test DISCOVERY_TIMEOUT 30)

add_subdirectory(rom)

if(QNEMU_ENABLE_COVERAGE)
    if(MSVC)
        find_program(OPENCPPCOVERAGE_EXECUTABLE NAMES OpenCppCoverage)
        if(NOT OPENCPPCOVERAGE_EXECUTABLE)
            message(FATAL_ERROR "QNEMU_ENABLE_COVERAGE is ON, but OpenCppCoverage was not found")
        endif()
        add_custom_target(
            coverage
            COMMAND ${OPENCPPCOVERAGE_EXECUTABLE}
                --cover_children
                --sources ${PROJECT_SOURCE_DIR}/qnemu
                --excluded_sources ${PROJECT_SOURCE_DIR}/tests
                --export_type=html:${CMAKE_BINARY_DIR}/coverage
                -- $<TARGET_FILE:qnemu_test>
            BYPRODUCTS ${CMAKE_BINARY_DIR}/coverage/index.html
            DEPENDS qnemu_test
            COMMENT "Running tests and generating coverage report")
    else()
        find_program(GCOVR_EXECUTABLE NAMES gcovr)
        if(NOT GCOVR_EXECUTABLE)
            message(FATAL_ERROR "QNEMU_ENABLE_COVERAGE is ON, but gcovr was not found")
        endif()
        add_custom_target(
            coverage
            COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
            COMMAND ${GCOVR_EXECUTABLE}
                --config ${PROJECT_SOURCE_DIR}/gcovr.cfg
                --root ${PROJECT_SOURCE_DIR}
                --filter ${PROJECT_SOURCE_DIR}/qnemu/
                --filter ${PROJECT_SOURCE_DIR}/tests/
                --xml ${CMAKE_BINARY_DIR}/coverage.xml
                --html-details ${CMAKE_BINARY_DIR}/coverage.html
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
            DEPENDS qnemu_test
            COMMENT "Running tests and generating coverage report")
    endif()
endif()
