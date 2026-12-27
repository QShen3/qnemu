import QtQuick
import QtQuick.Controls
import QNEmu 1.0

ApplicationWindow {
    id: gameWindow

    signal settingsRequested

    readonly property bool touchUi: Qt.platform.os === "android"
    readonly property real touchBarHeight: touchUi ? 46 : 0

    width: 320
    height: 288
    minimumWidth: touchUi ? 0 : 160
    minimumHeight: touchUi ? 0 : 144
    title: appController.windowTitle + (appController.paused ? qsTr(" (Paused)") : "")
    color: "black"

    function applyScale() {
        if (touchUi) {
            return;
        }
        const factor = appController.scaleFactor;
        width = Math.round(appController.frameWidth * 2 * factor);
        height = Math.round(appController.frameHeight * 2 * factor) + (menuBar ? menuBar.height : 0);
    }

    function present() {
        if (touchUi) {
            visibility = Window.FullScreen;
        } else {
            applyScale();
        }
        show();
        raise();
        requestActivate();
        Qt.callLater(function () {
            emulator.forceActiveFocus();
        });
    }

    Component.onCompleted: {
        appController.attachDisplay(emulator);
        if (appController.showingGame) {
            present();
        }
    }

    onActiveChanged: {
        if (active) {
            emulator.forceActiveFocus();
        } else {
            emulator.releaseAllButtons();
        }
    }

    onClosing: {
        emulator.releaseAllButtons();
        appController.showLibrary();
    }

    Connections {
        target: appController

        function onShowingGameChanged() {
            if (appController.showingGame) {
                gameWindow.present();
            } else {
                gameWindow.hide();
            }
        }

        function onScaleFactorChanged() {
            gameWindow.applyScale();
        }

        function onFrameSizeChanged() {
            gameWindow.applyScale();
        }

        function onStatusTextChanged() {
            toast.show(appController.statusText);
        }
    }

    menuBar: MenuBar {
        visible: !gameWindow.touchUi

        Menu {
            title: qsTr("&Game")

            MenuItem {
                text: appController.paused ? qsTr("&Resume") : qsTr("&Pause")
                action: Action {
                    text: appController.paused ? qsTr("&Resume") : qsTr("&Pause")
                    shortcut: "Space"
                    enabled: appController.hasGame
                    onTriggered: appController.togglePause()
                }
            }

            MenuSeparator {}

            MenuItem {
                text: qsTr("&Back to Library")
                action: Action {
                    text: qsTr("&Back to Library")
                    shortcut: "Ctrl+L"
                    onTriggered: appController.showLibrary()
                }
            }

            MenuItem {
                text: qsTr("&Screenshot")
                action: Action {
                    text: qsTr("&Screenshot")
                    shortcut: "Ctrl+Shift+S"
                    onTriggered: appController.takeScreenshot()
                }
            }

            MenuSeparator {}

            MenuItem {
                text: qsTr("S&ettings...")
                action: Action {
                    text: qsTr("S&ettings...")
                    shortcut: "Ctrl+,"
                    onTriggered: gameWindow.settingsRequested()
                }
            }

            MenuSeparator {}

            MenuItem {
                text: qsTr("&Close")
                action: Action {
                    text: qsTr("&Close")
                    shortcut: StandardKey.Close
                    onTriggered: gameWindow.close()
                }
            }
        }

        Menu {
            title: qsTr("&View")

            MenuItem {
                text: qsTr("&Library")
                action: Action {
                    text: qsTr("&Library")
                    shortcut: "Ctrl+L"
                    onTriggered: appController.showLibrary()
                }
            }
        }
    }

    Shortcut {
        sequence: "Ctrl+P"
        enabled: appController.hasGame
        onActivated: appController.togglePause()
    }

    Rectangle {
        anchors.fill: parent
        color: "black"

        Item {
            id: viewport

            readonly property real frameAspect: appController.frameWidth / appController.frameHeight
            readonly property real availableHeight: gameWindow.touchUi
                ? parent.height - gameWindow.touchBarHeight
                : parent.height
            width: Math.min(parent.width, availableHeight * frameAspect)
            height: width / frameAspect
            x: Math.round((parent.width - width) / 2)
            y: gameWindow.touchUi
                ? gameWindow.touchBarHeight
                : Math.round((parent.height - height) / 2)

            EmulatorItem {
                id: emulator

                anchors.fill: parent
                focus: true

                TapHandler {
                    onTapped: emulator.forceActiveFocus()
                }
            }
        }
    }

    // Touch-friendly replacement for the desktop menu bar on Android.
    Rectangle {
        id: touchBar

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: gameWindow.touchBarHeight
        visible: gameWindow.touchUi
        color: gameWindow.palette.window
        z: 45

        Row {
            anchors.left: parent.left
            anchors.leftMargin: 4
            anchors.verticalCenter: parent.verticalCenter
            spacing: 0

            ToolButton {
                text: qsTr("Library")
                font.pixelSize: 13
                implicitWidth: 66
                implicitHeight: 40
                onClicked: appController.showLibrary()
            }

            ToolButton {
                text: appController.paused ? qsTr("Resume") : qsTr("Pause")
                font.pixelSize: 13
                implicitWidth: 72
                implicitHeight: 40
                enabled: appController.hasGame
                onClicked: appController.togglePause()
            }

            ToolButton {
                text: qsTr("Screenshot")
                font.pixelSize: 13
                implicitWidth: 86
                implicitHeight: 40
                enabled: appController.hasGame
                onClicked: appController.takeScreenshot()
            }

            ToolButton {
                text: qsTr("Settings")
                font.pixelSize: 13
                implicitWidth: 70
                implicitHeight: 40
                onClicked: gameWindow.settingsRequested()
            }
        }
    }

    Rectangle {
        id: pauseOverlay

        anchors.centerIn: parent
        width: 240
        height: 112
        radius: 12
        color: "#d9000000"
        border.width: 1
        border.color: "#33ffffff"
        visible: appController.paused
        z: 40

        Column {
            anchors.centerIn: parent
            spacing: 4

            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Paused")
                color: "white"
                font.pixelSize: 22
                font.weight: Font.DemiBold
            }

            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: gameWindow.touchUi ? qsTr("Tap Resume to continue") : qsTr("Space or Ctrl+P to resume")
                color: "#b3ffffff"
                font.pixelSize: 11
            }
        }
    }

    TouchControls {
        id: touchControls

        anchors.fill: parent
        emulator: emulator
        gameBottom: viewport.y + viewport.height
        topInset: gameWindow.touchBarHeight
        visible: gameWindow.touchUi
        z: 30
    }

    StatusToast {
        id: toast
    }
}
