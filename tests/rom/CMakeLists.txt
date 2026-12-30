# Shared settings for the headless console test-ROM runners.  Each console
# keeps its runner, ROM fixtures and curated CTest lists under its own
# subdirectory (gb/, fc/); this file only owns the common options.
set(QNEMU_TEST_ROM_ROOT "${PROJECT_SOURCE_DIR}/third_party" CACHE PATH
    "Directory containing the test ROM submodules")
option(QNEMU_ENABLE_ROM_TESTS
    "Register the curated console test ROMs with CTest when available" ON)

add_subdirectory(gb)
add_subdirectory(fc)
