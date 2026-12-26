# Host-side core services shared by all console implementations.
add_library(qnemu_core STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/CompositeRomInspector.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/CompositeSessionHost.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/EmulationLoop.cpp)
set_target_properties(qnemu_core PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(qnemu_core PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(qnemu_core PRIVATE qnemu_warnings)
