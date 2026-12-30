add_executable(
    fc_test_runner
    main.cpp)
set_target_properties(fc_test_runner PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(fc_test_runner PRIVATE ${PROJECT_SOURCE_DIR})
target_link_libraries(fc_test_runner PRIVATE
    qnemu_warnings
    fc)

if(QNEMU_ENABLE_ROM_TESTS)
    set(NES_TEST_ROM_ROOT "${QNEMU_TEST_ROM_ROOT}/nes-test-roms")
    set(NESTEST_ROM "${NES_TEST_ROM_ROOT}/other/nestest.nes")
    set(NESTEST_LOG "${NES_TEST_ROM_ROOT}/other/nestest.log")

    if(EXISTS "${NESTEST_ROM}" AND EXISTS "${NESTEST_LOG}")
        add_test(
            NAME rom_fc_nestest
            COMMAND fc_test_runner "${NESTEST_ROM}" --nestest-log "${NESTEST_LOG}")
        set_tests_properties(rom_fc_nestest PROPERTIES
            TIMEOUT 120
            LABELS "rom;nes;cpu")
    elseif(NOT EXISTS "${NES_TEST_ROM_ROOT}")
        message(STATUS
            "nes-test-roms submodule not initialized; FC ROM tests disabled")
    endif()
endif()

set(QNEMU_FC_TEST_ROMS_DIR "" CACHE PATH
    "Directory tree containing extra .nes test ROMs")
if(QNEMU_FC_TEST_ROMS_DIR)
    file(GLOB_RECURSE QNEMU_FC_TEST_ROMS "${QNEMU_FC_TEST_ROMS_DIR}/*.nes")
    foreach(ROM IN LISTS QNEMU_FC_TEST_ROMS)
        file(RELATIVE_PATH ROM_RELATIVE "${QNEMU_FC_TEST_ROMS_DIR}" "${ROM}")
        string(MAKE_C_IDENTIFIER "rom_fc_${ROM_RELATIVE}" TEST_NAME)
        add_test(NAME "${TEST_NAME}" COMMAND fc_test_runner "${ROM}")
        set_tests_properties("${TEST_NAME}" PROPERTIES TIMEOUT 120 LABELS "rom;nes")
    endforeach()
endif()
