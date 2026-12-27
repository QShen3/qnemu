import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Window

ApplicationWindow {
    id: settingsWindow

    property var settings: appController.settings
    property var parentWindow: null
    property int currentPage: 0
    property string capturingButton: ""

    readonly property bool touchUi: Qt.platform.os === "android"

    readonly property var navItems: {
        const items = [{
            title: qsTr("General"),
            subtitle: qsTr("Display, audio, startup and storage"),
            platformId: ""
        }];
        const summaries = appController.library.platformSummaries;
        for (let i = 0; i < summaries.length; ++i) {
            items.push({
                title: summaries[i].displayName,
                subtitle: qsTr("%1 library").arg(summaries[i].displayName),
                platformId: summaries[i].id
            });
        }
        items.push({
            title: qsTr("Controls"),
            subtitle: qsTr("Profiles and key bindings"),
            platformId: ""
        });
        return items;
    }
    readonly property var launchPlatforms: [
        {
            value: "gb",
            label: qsTr("Game Boy")
        },
        {
            value: "sgb",
            label: qsTr("Super Game Boy")
        },
        {
            value: "gbc",
            label: qsTr("Game Boy Color")
        }
    ]
    readonly property var keyActions: [
        {
            name: "up",
            label: qsTr("Up")
        },
        {
            name: "down",
            label: qsTr("Down")
        },
        {
            name: "left",
            label: qsTr("Left")
        },
        {
            name: "right",
            label: qsTr("Right")
        },
        {
            name: "a",
            label: qsTr("A")
        },
        {
            name: "b",
            label: qsTr("B")
        },
        {
            name: "select",
            label: qsTr("Select")
        },
        {
            name: "start",
            label: qsTr("Start")
        },
        {
            name: "tiltLeft",
            label: qsTr("Tilt left")
        },
        {
            name: "tiltRight",
            label: qsTr("Tilt right")
        },
        {
            name: "tiltUp",
            label: qsTr("Tilt up")
        },
        {
            name: "tiltDown",
            label: qsTr("Tilt down")
        }
    ]

    Theme {
        id: uiTheme
        palette: settingsWindow.palette
    }

    title: qsTr("QNEmu Settings")
    width: touchUi ? Screen.desktopAvailableWidth : 760
    height: touchUi ? Screen.desktopAvailableHeight : 720
    minimumWidth: touchUi ? 0 : 680
    minimumHeight: touchUi ? 0 : 560
    modality: Qt.ApplicationModal
    flags: Qt.Dialog
    transientParent: parentWindow

    function positionOn(anchor) {
        const target = anchor || parentWindow;
        if (!target) {
            return;
        }
        x = Math.round(target.x + (target.width - width) / 2);
        y = Math.round(target.y + (target.height - height) / 2);
    }

    function showPage(index, anchor) {
        if (index >= 0 && index < navItems.length) {
            currentPage = index;
        }
        if (touchUi) {
            x = 0;
            y = 0;
        } else if (!visible) {
            const target = anchor || parentWindow;
            if (target) {
                transientParent = target;
                positionOn(target);
            }
        }
        show();
        raise();
        requestActivate();
    }

    function showPlatformPage(platformId, anchor) {
        for (let i = 0; i < navItems.length; ++i) {
            if (navItems[i].platformId === platformId) {
                showPage(i, anchor);
                return;
            }
        }
        showPage(0, anchor);
    }

    function launchPlatformIndex(value) {
        for (let i = 0; i < launchPlatforms.length; ++i) {
            if (launchPlatforms[i].value === value) {
                return i;
            }
        }
        return 0;
    }

    function buttonLabel(name) {
        for (let i = 0; i < keyActions.length; ++i) {
            if (keyActions[i].name === name) {
                return keyActions[i].label;
            }
        }
        return name;
    }

    function addProfile() {
        if (newProfileName.text.trim() === "") {
            return;
        }
        settings.addKeyProfile(newProfileName.text);
        newProfileName.text = "";
    }

    function foundText(count) {
        return count === 1 ? qsTr("1 game found") : qsTr("%1 games found").arg(count);
    }

    function libraryFolderHelp(platformId) {
        switch (platformId) {
        case "gbc":
            return qsTr("ROMs are scanned recursively from this folder and classified by cartridge header. Only CGB-only cartridges appear in this library.");
        case "fc":
            return qsTr("ROMs are scanned recursively from this folder. FC (NES) images are recognised by their iNES or NES 2.0 header.");
        default:
            return qsTr("ROMs are scanned recursively from this folder and classified by cartridge header, not file extension. Dual-mode cartridges stay in the GB library.");
        }
    }

    onClosing: capturingButton = ""

    Shortcut {
        sequence: "Esc"
        enabled: settingsWindow.capturingButton === ""
        onActivated: settingsWindow.close()
    }

    background: Rectangle {
        color: uiTheme.window
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.preferredWidth: 200
            Layout.fillHeight: true
            visible: !settingsWindow.touchUi
            color: uiTheme.sidebar

            Rectangle {
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.right: parent.right
                width: 1
                color: uiTheme.separator
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 3

                Label {
                    text: qsTr("Settings")
                    color: uiTheme.windowText
                    font.pixelSize: 20
                    font.weight: Font.DemiBold
                }

                Label {
                    text: qsTr("QNEmu")
                    color: uiTheme.mutedText
                    font.pixelSize: 11
                    Layout.bottomMargin: 12
                }

                Repeater {
                    model: settingsWindow.navItems

                    ItemDelegate {
                        id: navItem

                        Layout.fillWidth: true
                        height: 36
                        leftPadding: 10
                        rightPadding: 10
                        hoverEnabled: true

                        background: Rectangle {
                            radius: 7
                            color: settingsWindow.currentPage === index ? uiTheme.withAlpha(uiTheme.highlight, 0.18) : navItem.hovered ? uiTheme.hover : "transparent"
                        }

                        contentItem: RowLayout {
                            spacing: 8

                            Rectangle {
                                Layout.preferredWidth: 3
                                Layout.preferredHeight: 16
                                radius: 2
                                color: settingsWindow.currentPage === index ? uiTheme.accent : "transparent"
                            }

                            Label {
                                Layout.fillWidth: true
                                text: modelData.title
                                color: settingsWindow.currentPage === index ? uiTheme.windowText : uiTheme.mutedText
                                font.pixelSize: 12
                                font.weight: settingsWindow.currentPage === index ? Font.DemiBold : Font.Normal
                                elide: Text.ElideRight
                            }
                        }

                        onClicked: settingsWindow.currentPage = index
                    }
                }

                Item {
                    Layout.fillHeight: true
                }

                Label {
                    text: qsTr("Version %1").arg(Qt.application.version)
                    color: uiTheme.faintText
                    font.pixelSize: 11
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: settingsWindow.touchUi ? 12 : 24
            spacing: settingsWindow.touchUi ? 10 : 14

            RowLayout {
                visible: settingsWindow.touchUi
                Layout.fillWidth: true
                spacing: 8

                ComboBox {
                    Layout.fillWidth: true
                    implicitHeight: 38
                    model: settingsWindow.navItems.map(function (item) {
                        return item.title;
                    })
                    currentIndex: settingsWindow.currentPage
                    onActivated: settingsWindow.currentPage = currentIndex
                }

                ToolButton {
                    text: qsTr("Close")
                    font.pixelSize: 13
                    implicitWidth: 64
                    implicitHeight: 38
                    onClicked: settingsWindow.close()
                }
            }

            ColumnLayout {
                spacing: 2

                Label {
                    text: settingsWindow.navItems[settingsWindow.currentPage].title
                    color: uiTheme.windowText
                    font.pixelSize: 22
                    font.weight: Font.DemiBold
                }

                Label {
                    text: settingsWindow.navItems[settingsWindow.currentPage].subtitle
                    color: uiTheme.mutedText
                    font.pixelSize: 11
                }
            }

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: settingsWindow.currentPage

                ScrollView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    contentWidth: availableWidth
                    clip: true

                    ColumnLayout {
                        width: parent.width
                        spacing: 14

                        SettingsCard {
                            theme: uiTheme
                            title: qsTr("Display")

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2

                                    Label {
                                        text: qsTr("Game window scale")
                                        color: uiTheme.windowText
                                        font.pixelSize: 12
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        text: qsTr("Only the game window: 100% is 320×288 (SGB border 512×448); 200% is 640×576 (SGB 1024×896). The library window is independent.")
                                        color: uiTheme.mutedText
                                        font.pixelSize: 11
                                        wrapMode: Text.WordWrap
                                    }
                                }

                                ComboBox {
                                    Layout.preferredWidth: 130
                                    model: ["100%", "150%", "200%"]
                                    currentIndex: settings.scalePercent === 100 ? 0 : settings.scalePercent === 150 ? 1 : 2
                                    onActivated: settings.scalePercent = [100, 150, 200][currentIndex]
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                height: 1
                                color: uiTheme.separator
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2

                                    Label {
                                        text: qsTr("Play sound")
                                        color: uiTheme.windowText
                                        font.pixelSize: 12
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        text: qsTr("Turn off to mute the emulator's audio output.")
                                        color: uiTheme.mutedText
                                        font.pixelSize: 11
                                        wrapMode: Text.WordWrap
                                    }
                                }

                                Switch {
                                    checked: settings.soundEnabled
                                    onToggled: settings.soundEnabled = checked
                                }
                            }
                        }

                        SettingsCard {
                            theme: uiTheme
                            title: qsTr("Accelerometer")

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2

                                    Label {
                                        text: qsTr("Use system accelerometer")
                                        color: uiTheme.windowText
                                        font.pixelSize: 12
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        text: settings.systemAccelerometerAvailable
                                            ? qsTr("A system motion sensor was detected. Disable this to use the keyboard tilt bindings instead.")
                                            : qsTr("No system motion sensor was detected. Keyboard tilt bindings are available on the Controls page.")
                                        color: uiTheme.mutedText
                                        font.pixelSize: 11
                                        wrapMode: Text.WordWrap
                                    }
                                }

                                Switch {
                                    enabled: settings.systemAccelerometerAvailable
                                    checked: settings.useSystemAccelerometer
                                    onToggled: settings.useSystemAccelerometer = checked
                                }
                            }
                        }

                        SettingsCard {
                            theme: uiTheme
                            title: qsTr("Game Boy Camera")

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2

                                    Label {
                                        text: qsTr("Use system camera")
                                        color: uiTheme.windowText
                                        font.pixelSize: 12
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        text: settings.systemCameraAvailable
                                            ? qsTr("A system camera was detected. Disable this to use the virtual camera image below.")
                                            : qsTr("No system camera was detected. The virtual camera image below is used.")
                                        color: uiTheme.mutedText
                                        font.pixelSize: 11
                                        wrapMode: Text.WordWrap
                                    }
                                }

                                Switch {
                                    enabled: settings.systemCameraAvailable
                                    checked: settings.useSystemCamera
                                    onToggled: settings.useSystemCamera = checked
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                height: 1
                                color: uiTheme.separator
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Label {
                                    text: qsTr("Virtual camera image")
                                    color: uiTheme.windowText
                                    font.pixelSize: 12
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("Used when the system camera is unavailable or disabled. The image is center-cropped and scaled to 128×112; leave it empty for the built-in test card.")
                                    color: uiTheme.mutedText
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    Layout.topMargin: 4
                                    spacing: 8

                                    TextField {
                                        Layout.fillWidth: true
                                        text: settings.virtualCameraImage
                                        placeholderText: qsTr("Built-in test card")
                                        onEditingFinished: settings.virtualCameraImage = text
                                    }

                                    Button {
                                        text: qsTr("Browse…")
                                        onClicked: cameraImageDialog.open()
                                    }

                                    Button {
                                        text: qsTr("Clear")
                                        enabled: settings.virtualCameraImage !== ""
                                        onClicked: settings.virtualCameraImage = ""
                                    }
                                }
                            }
                        }

                        SettingsCard {
                            theme: uiTheme
                            title: qsTr("Startup platform")

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2

                                    Label {
                                        text: qsTr("Grey cartridges")
                                        color: uiTheme.windowText
                                        font.pixelSize: 12
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        text: qsTr("DMG-only cartridges. Game Boy runs them in monochrome; Super Game Boy and Game Boy Color add their own color handling.")
                                        color: uiTheme.mutedText
                                        font.pixelSize: 11
                                        wrapMode: Text.WordWrap
                                    }
                                }

                                ComboBox {
                                    Layout.preferredWidth: 210
                                    model: settingsWindow.launchPlatforms
                                    textRole: "label"
                                    currentIndex: settingsWindow.launchPlatformIndex(settings.dmgOnlyLaunchPlatform)
                                    onActivated: settings.dmgOnlyLaunchPlatform = settingsWindow.launchPlatforms[currentIndex].value
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                height: 1
                                color: uiTheme.separator
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2

                                    Label {
                                        text: qsTr("Dual-mode cartridges")
                                        color: uiTheme.windowText
                                        font.pixelSize: 12
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        text: qsTr("Cartridges with the CGB flag 0x80. Game Boy and Super Game Boy use the DMG path; Game Boy Color uses the native CGB path.")
                                        color: uiTheme.mutedText
                                        font.pixelSize: 11
                                        wrapMode: Text.WordWrap
                                    }
                                }

                                ComboBox {
                                    Layout.preferredWidth: 210
                                    model: settingsWindow.launchPlatforms
                                    textRole: "label"
                                    currentIndex: settingsWindow.launchPlatformIndex(settings.dualModeLaunchPlatform)
                                    onActivated: settings.dualModeLaunchPlatform = settingsWindow.launchPlatforms[currentIndex].value
                                }
                            }

                            Label {
                                Layout.fillWidth: true
                                text: qsTr("CGB-only cartridges (flag 0xC0) always start on Game Boy Color. The launch platform is applied when a game is opened.")
                                color: uiTheme.mutedText
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                            }
                        }

                        SettingsCard {
                            theme: uiTheme
                            title: qsTr("Screenshots")

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2

                                    Label {
                                        text: qsTr("Folder")
                                        color: uiTheme.windowText
                                        font.pixelSize: 12
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        text: qsTr("Saved as ROM name plus date.")
                                        color: uiTheme.mutedText
                                        font.pixelSize: 11
                                        wrapMode: Text.WordWrap
                                    }

                                    RowLayout {
                                        Layout.fillWidth: true
                                        Layout.topMargin: 4
                                        spacing: 8

                                        TextField {
                                            Layout.fillWidth: true
                                            text: settings.screenshotDirectory
                                            onEditingFinished: settings.screenshotDirectory = text
                                        }

                                        Button {
                                            text: qsTr("Browse…")
                                            onClicked: {
                                                folderDialog.target = "screenshots";
                                                folderDialog.open();
                                            }
                                        }
                                    }
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                ColumnLayout {
                                    Layout.preferredWidth: 120
                                    spacing: 2

                                    Label {
                                        text: qsTr("Format")
                                        color: uiTheme.windowText
                                        font.pixelSize: 12
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        text: qsTr("Formats provided by Qt.")
                                        color: uiTheme.mutedText
                                        font.pixelSize: 11
                                        wrapMode: Text.WordWrap
                                    }
                                }

                                ComboBox {
                                    Layout.preferredWidth: 130
                                    model: settings.screenshotFormats
                                    currentIndex: Math.max(0, settings.screenshotFormats.indexOf(settings.screenshotFormat))
                                    onActivated: settings.screenshotFormat = settings.screenshotFormats[currentIndex]
                                }

                                Item {
                                    Layout.fillWidth: true
                                }
                            }
                        }

                        SettingsCard {
                            theme: uiTheme
                            title: qsTr("Storage")

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2

                                    Label {
                                        text: qsTr("Save folder")
                                        color: uiTheme.windowText
                                        font.pixelSize: 12
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        text: qsTr("Battery saves and RTC data.")
                                        color: uiTheme.mutedText
                                        font.pixelSize: 11
                                        wrapMode: Text.WordWrap
                                    }

                                    RowLayout {
                                        Layout.fillWidth: true
                                        Layout.topMargin: 4
                                        spacing: 8

                                        TextField {
                                            Layout.fillWidth: true
                                            text: settings.savePath
                                            onEditingFinished: settings.savePath = text
                                        }

                                        Button {
                                            text: qsTr("Browse…")
                                            onClicked: {
                                                folderDialog.target = "saves";
                                                folderDialog.open();
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        Item {
                            Layout.fillHeight: true
                        }
                    }
                }

                Repeater {
                    model: appController.library.platforms

                    ScrollView {
                        id: platformSettingsPage

                        required property string platformId
                        required property string displayName
                        required property int count
                        required property string libraryPath

                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        contentWidth: availableWidth
                        clip: true

                        ColumnLayout {
                            width: parent.width
                            spacing: 14

                            SettingsCard {
                                theme: uiTheme
                                title: qsTr("Library folder")

                                Label {
                                    Layout.fillWidth: true
                                    text: settingsWindow.libraryFolderHelp(platformSettingsPage.platformId)
                                    color: uiTheme.mutedText
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10

                                    TextField {
                                        Layout.fillWidth: true
                                        text: platformSettingsPage.libraryPath
                                        onEditingFinished: settings.setLibraryPath(platformSettingsPage.platformId, text)
                                    }

                                    Button {
                                        text: qsTr("Browse…")
                                        onClicked: {
                                            folderDialog.target = "platform";
                                            folderDialog.targetPlatform = platformSettingsPage.platformId;
                                            folderDialog.open();
                                        }
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true

                                    Label {
                                        text: settingsWindow.foundText(platformSettingsPage.count)
                                        color: uiTheme.mutedText
                                        font.pixelSize: 11
                                    }

                                    Item {
                                        Layout.fillWidth: true
                                    }

                                    Button {
                                        text: qsTr("Rescan")
                                        onClicked: appController.refreshLibrary()
                                    }
                                }
                            }

                            SettingsCard {
                                theme: uiTheme
                                title: qsTr("Emulation")
                                visible: platformSettingsPage.platformId === "gbc"

                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("Hardware: Game Boy Color (CGB)")
                                    color: uiTheme.windowText
                                    font.pixelSize: 12
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("GBC-only cartridges always launch in CGB mode and cannot run as DMG or SGB. Launch platform preferences for grey and dual-mode cartridges live on the General page.")
                                    color: uiTheme.mutedText
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("The CGB boot ROM runs at startup and picks the per-game compatibility palette for DMG-only cartridges. Hold a direction, optionally with A/B, while the logo is shown to choose one of the 16 manual combinations.")
                                    color: uiTheme.mutedText
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                }
                            }

                            Item {
                                Layout.fillHeight: true
                            }
                        }
                    }
                }

                ScrollView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    contentWidth: availableWidth
                    clip: true

                    ColumnLayout {
                        width: parent.width
                        spacing: 14

                        SettingsCard {
                            theme: uiTheme
                            title: qsTr("Profile")

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                Label {
                                    Layout.preferredWidth: 100
                                    text: qsTr("Active profile")
                                    color: uiTheme.windowText
                                    font.pixelSize: 12
                                }

                                ComboBox {
                                    Layout.fillWidth: true
                                    model: settings.profileNames
                                    currentIndex: Math.max(0, settings.profileNames.indexOf(settings.activeKeyProfile))
                                    onActivated: settings.activeKeyProfile = settings.profileNames[currentIndex]
                                }

                                Button {
                                    text: qsTr("Delete")
                                    enabled: settings.profileNames.length > 1
                                    onClicked: settings.removeKeyProfile(settings.activeKeyProfile)
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                TextField {
                                    id: newProfileName
                                    Layout.fillWidth: true
                                    placeholderText: qsTr("New profile name")
                                    onAccepted: settingsWindow.addProfile()
                                }

                                Button {
                                    text: qsTr("Add profile")
                                    onClicked: settingsWindow.addProfile()
                                }
                            }
                        }

                        SettingsCard {
                            theme: uiTheme
                            title: qsTr("Key bindings")

                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Click a key button, then press the new key. Esc cancels.")
                                color: uiTheme.mutedText
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                            }

                            GridLayout {
                                Layout.fillWidth: true
                                columns: 2
                                columnSpacing: 16
                                rowSpacing: 8

                                Repeater {
                                    model: settingsWindow.keyActions

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 8

                                        Label {
                                            Layout.preferredWidth: 56
                                            text: modelData.label
                                            color: uiTheme.mutedText
                                            font.pixelSize: 11
                                        }

                                        Button {
                                            Layout.fillWidth: true
                                            text: settings.keyName(settings.activeKeyBindings[modelData.name] || 0)
                                            onClicked: {
                                                settingsWindow.capturingButton = modelData.name;
                                                captureOverlay.forceActiveFocus();
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        Item {
                            Layout.fillHeight: true
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true

                Label {
                    text: qsTr("Changes are applied immediately.")
                    color: uiTheme.faintText
                    font.pixelSize: 11
                }

                Item {
                    Layout.fillWidth: true
                }

                Button {
                    text: qsTr("Close")
                    onClicked: settingsWindow.close()
                }
            }
        }
    }

    FileDialog {
        id: cameraImageDialog

        title: qsTr("Choose virtual camera image")
        nameFilters: [qsTr("Images (*.png *.jpg *.jpeg *.bmp *.webp *.gif *.tif *.tiff)"), qsTr("All files (*)")]

        onAccepted: settings.virtualCameraImage = appController.localPath(selectedFile)
    }

    FolderDialog {
        id: folderDialog

        property string target
        property string targetPlatform: ""

        title: qsTr("Choose folder")

        onAccepted: {
            const path = appController.localPath(selectedFolder);
            if (target === "platform") {
                settings.setLibraryPath(targetPlatform, path);
            } else if (target === "saves") {
                settings.savePath = path;
            } else if (target === "screenshots") {
                settings.screenshotDirectory = path;
            }
        }
    }

    Item {
        id: captureOverlay

        anchors.fill: parent
        visible: settingsWindow.capturingButton !== ""
        focus: visible
        z: 100

        Rectangle {
            anchors.fill: parent
            color: "#66000000"
        }

        Rectangle {
            anchors.centerIn: parent
            width: 360
            height: 150
            radius: 12
            color: uiTheme.card
            border.width: 1
            border.color: uiTheme.border

            ColumnLayout {
                anchors.centerIn: parent
                spacing: 6

                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Press a key for")
                    color: uiTheme.mutedText
                    font.pixelSize: 11
                }

                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: settingsWindow.buttonLabel(settingsWindow.capturingButton)
                    color: uiTheme.windowText
                    font.pixelSize: 20
                    font.weight: Font.DemiBold
                }

                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Esc to cancel")
                    color: uiTheme.faintText
                    font.pixelSize: 11
                }
            }
        }

        Keys.onPressed: function (event) {
            if (event.key === Qt.Key_Escape) {
                settingsWindow.capturingButton = "";
            } else {
                settings.setKeyBinding(settings.activeKeyProfile, settingsWindow.capturingButton, event.key);
                settingsWindow.capturingButton = "";
            }
            event.accepted = true;
        }

        onVisibleChanged: {
            if (visible) {
                forceActiveFocus();
            }
        }
    }
}
