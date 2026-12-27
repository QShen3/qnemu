add_subdirectory(core)
add_subdirectory(sound)
add_subdirectory(save)
add_subdirectory(gb)
add_subdirectory(fc)

# Qt/QML host layer shared by the application and the UI tests.
add_library(qnemu_ui STATIC
    ui/AppController.cpp
    ui/AppSettings.cpp
    ui/CameraImage.cpp
    ui/EmulatorItem.cpp
    ui/GameLibrary.cpp
    ui/RomArchive.cpp
    ui/RomDatabase.cpp
    ui/SavePaths.cpp
    ui/SaveSlotService.cpp
    ui/SystemAccelerometer.cpp
    ui/SystemCamera.cpp)
set_target_properties(qnemu_ui PROPERTIES
    AUTOMOC ON AUTOUIC OFF AUTORCC OFF)
target_include_directories(qnemu_ui PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(
    qnemu_ui
    PUBLIC
        gb
        fc_cartridge
        sound
        ${QNEMU_LIBARCHIVE_TARGET}
        Qt6::Core
        Qt6::Gui
        Qt6::Multimedia
        Qt6::Concurrent
        Qt6::Sensors
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::QuickDialogs2
    PRIVATE
        qnemu_warnings)

if(ANDROID)
    # The static Android libarchive we link is built with zlib support.
    target_link_libraries(qnemu_ui PUBLIC z)

    qt_add_executable(qnemu main.cpp)
    set_target_properties(qnemu PROPERTIES
        QT_ANDROID_PACKAGE_NAME "cc.qshen.qnemu"
        QT_ANDROID_APP_NAME "QNEmu"
        QT_ANDROID_VERSION_NAME "0.1.0"
        QT_ANDROID_VERSION_CODE "1"
    )
else()
    add_executable(qnemu main.cpp)
endif()
qt_add_resources(qnemu "qml"
    PREFIX "/qml"
    BASE ui
    FILES
        ui/Main.qml
        ui/GameWindow.qml
        ui/TouchControls.qml
        ui/LinkWindow.qml
        ui/LinkPlayDialog.qml
        ui/SaveManagerDialog.qml
        ui/LibraryPage.qml
        ui/FilterComboBox.qml
        ui/SettingsDialog.qml
        ui/Theme.qml
        ui/SettingsCard.qml
        ui/EmptyLibrary.qml
        ui/StatusToast.qml)
qt_add_resources(qnemu "romdb"
    PREFIX "/data"
    BASE data
    FILES
        data/romdb.json)
target_link_libraries(
    qnemu
    PRIVATE
        qnemu_warnings
        qnemu_ui)
