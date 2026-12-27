import QtQuick

// On-screen gamepad used on touch devices (Android): a D-pad on the left,
// A/B buttons on the right and Select/Start above them.  Each button is its
// own MultiPointTouchArea so several buttons can be held at once.
Item {
    id: root

    property Item emulator: null
    // Vertical position of the game viewport's bottom edge, in the same
    // coordinate system as this overlay (used to place Select/Start below
    // the screen in portrait).
    property real gameBottom: 0
    // Height of the game window's touch toolbar above this overlay.
    property real topInset: 0

    readonly property real unit: Math.min(width, height)
    readonly property real dpadSize: Math.round(unit * 0.44)
    readonly property real actionSize: Math.round(unit * 0.21)
    readonly property real margin: Math.round(unit * 0.05)

    component PadButton: Rectangle {
        id: button
        property string buttonName: ""
        property string label: ""
        property bool round: true
        property bool down: false
        radius: round ? Math.min(width, height) / 2 : Math.round(height / 2)

        color: down ? "#b3ffffff" : "#73000000"
        border.color: down ? "#ffffffff" : "#b3ffffff"
        border.width: 1

        Text {
            anchors.centerIn: parent
            text: button.label
            color: button.down ? "#e6000000" : "#ffffffff"
            font.pixelSize: button.round
                ? Math.max(12, Math.round(Math.min(button.width, button.height) * 0.42))
                : Math.min(14, Math.max(10, Math.round(button.height * 0.42)))
            font.bold: true
        }

        MultiPointTouchArea {
            id: touchArea
            anchors.fill: parent
            mouseEnabled: false
            onPressed: function (touchPoints) {
                button.down = true;
                if (root.emulator) {
                    root.emulator.pressVirtualButton(button.buttonName);
                }
            }
            onReleased: function (touchPoints) {
                button.down = false;
                if (root.emulator) {
                    root.emulator.releaseVirtualButton(button.buttonName);
                }
            }
            onCanceled: function (touchPoints) {
                button.down = false;
                if (root.emulator) {
                    root.emulator.releaseVirtualButton(button.buttonName);
                }
            }
        }
    }

    Item {
        id: dpad
        width: root.dpadSize
        height: root.dpadSize
        anchors.left: parent.left
        anchors.leftMargin: root.margin
        anchors.bottom: parent.bottom
        anchors.bottomMargin: root.margin

        readonly property real cell: width / 3

        PadButton {
            buttonName: "up"
            label: "\u25B2"
            width: dpad.cell
            height: dpad.cell
            x: dpad.cell
            y: 0
        }
        PadButton {
            buttonName: "left"
            label: "\u25C0"
            width: dpad.cell
            height: dpad.cell
            x: 0
            y: dpad.cell
        }
        PadButton {
            buttonName: "right"
            label: "\u25B6"
            width: dpad.cell
            height: dpad.cell
            x: dpad.cell * 2
            y: dpad.cell
        }
        PadButton {
            buttonName: "down"
            label: "\u25BC"
            width: dpad.cell
            height: dpad.cell
            x: dpad.cell
            y: dpad.cell * 2
        }
    }

    Item {
        id: abpad
        width: root.actionSize * 2
        height: root.actionSize * 2
        anchors.right: parent.right
        anchors.rightMargin: root.margin
        anchors.bottom: parent.bottom
        anchors.bottomMargin: root.margin

        PadButton {
            buttonName: "b"
            label: "B"
            width: root.actionSize
            height: root.actionSize
            x: 0
            y: abpad.height - height
        }
        PadButton {
            buttonName: "a"
            label: "A"
            width: root.actionSize
            height: root.actionSize
            x: abpad.width - width
            y: 0
        }
    }

    Row {
        id: systemButtons

        readonly property bool portrait: root.height > root.width

        x: portrait ? Math.round((root.width - width) / 2) : root.margin
        y: portrait
            ? Math.min(root.gameBottom + 12,
                root.height - root.dpadSize - root.margin - height - 8)
            : root.topInset + 8
        spacing: portrait ? 16 : 12

        PadButton {
            buttonName: "select"
            label: "SELECT"
            round: false
            width: systemButtons.portrait ? 92 : 82
            height: systemButtons.portrait ? 38 : 34
        }
        PadButton {
            buttonName: "start"
            label: "START"
            round: false
            width: systemButtons.portrait ? 92 : 82
            height: systemButtons.portrait ? 38 : 34
        }
    }
}
