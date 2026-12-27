import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: page

    signal addGameRequested
    signal openRomRequested
    signal settingsRequested(string platform)
    signal settingsDialogRequested
    signal linkPlayRequested(var paths, var titles, bool infrared)
    signal saveDataRequested(string path, string title)

    readonly property bool touchUi: Qt.platform.os === "android"

    /// Application palette passed from the main window so custom labels follow
    /// the system light/dark theme.
    property var theme

    property var linkSelectedPaths: []
    property var linkSelectedTitles: []
    property int linkPlayerCount: 2
    property bool linkInfrared: false
    property bool linkSelecting: false

    function beginLinkSelection(firstPath, firstTitle, playerCount, infrared) {
        page.linkInfrared = infrared === true;
        page.linkPlayerCount = page.linkInfrared
            ? 2
            : (playerCount === 4 ? 4 : 2);
        page.linkSelectedPaths = firstPath === "" ? [] : [firstPath];
        page.linkSelectedTitles = firstTitle === "" ? [] : [firstTitle];
        page.linkSelecting = true;
    }

    function cancelLinkSelection() {
        page.linkSelecting = false;
        page.linkSelectedPaths = [];
        page.linkSelectedTitles = [];
    }

    function setLinkInfrared(infrared) {
        page.linkInfrared = infrared === true;
        if (page.linkInfrared) {
            page.linkPlayerCount = 2;
        }
    }

    function setLinkPlayerCount(count) {
        page.linkPlayerCount = page.linkInfrared
            ? 2
            : (count === 4 ? 4 : 2);
        if (page.linkSelectedPaths.length > page.linkPlayerCount) {
            page.linkSelectedPaths =
                page.linkSelectedPaths.slice(0, page.linkPlayerCount);
            page.linkSelectedTitles =
                page.linkSelectedTitles.slice(0, page.linkPlayerCount);
        }
        if (page.linkSelectedPaths.length === page.linkPlayerCount
            && page.linkPlayerCount > 0) {
            const paths = page.linkSelectedPaths.slice();
            const titles = page.linkSelectedTitles.slice();
            const infrared = page.linkInfrared;
            page.cancelLinkSelection();
            page.linkPlayRequested(paths, titles, infrared);
        }
    }

    function chooseLinkGame(path, title) {
        if (!page.linkSelecting || path === "") {
            return false;
        }

        const paths = page.linkSelectedPaths.slice();
        const titles = page.linkSelectedTitles.slice();
        paths.push(path);
        titles.push(title);

        if (paths.length >= page.linkPlayerCount) {
            const selectedPaths = paths.slice(0, page.linkPlayerCount);
            const selectedTitles = titles.slice(0, page.linkPlayerCount);
            const infrared = page.linkInfrared;
            page.cancelLinkSelection();
            page.linkPlayRequested(selectedPaths, selectedTitles, infrared);
        } else {
            page.linkSelectedPaths = paths;
            page.linkSelectedTitles = titles;
        }
        return true;
    }

    function sameGameLink() {
        if (page.linkSelectedPaths.length === 0) {
            return;
        }
        const paths = [];
        const titles = [];
        const firstPath = page.linkSelectedPaths[0];
        const firstTitle = page.linkSelectedTitles[0];
        for (let player = 0; player < page.linkPlayerCount; ++player) {
            paths.push(firstPath);
            titles.push(firstTitle);
        }
        const infrared = page.linkInfrared;
        page.cancelLinkSelection();
        page.linkPlayRequested(paths, titles, infrared);
    }

    function gameCountText() {
        if (appController.library.loading) {
            return qsTr("Scanning game library...");
        }
        const count = appController.library.totalCount;
        if (appController.library.filtering) {
            return count === 1 ? qsTr("1 matching game") : qsTr("%1 matching games").arg(count);
        }
        if (count === 0) {
            return qsTr("No games in your library");
        }
        return count === 1 ? qsTr("1 game in your library") : qsTr("%1 games in your library").arg(count);
    }

    function statusLabel(status) {
        switch (status) {
        case "official":
            return qsTr("Official");
        case "aftermarket":
            return qsTr("Aftermarket");
        case "unlicensed":
            return qsTr("Unlicensed");
        case "proto":
            return qsTr("Prototype");
        case "pirate":
            return qsTr("Pirate");
        case "homebrew":
            return qsTr("Homebrew");
        case "demo":
            return qsTr("Demo");
        default:
            return "";
        }
    }

    function statusColor(status) {
        if (status === "official") {
            return page.theme.accent;
        }
        if (status === "aftermarket" || status === "demo") {
            return page.theme.withAlpha(page.theme.windowText, 0.14);
        }
        return page.theme.warning;
    }

    function statusTextColor(status) {
        if (status === "official") {
            return page.theme.accentText;
        }
        if (status === "aftermarket" || status === "demo") {
            return page.theme.windowText;
        }
        return "#1b1b1b";
    }

    function badgeColor(platformId) {
        switch (platformId) {
        case "gbc":
            return page.theme.gbc;
        case "fc":
            return page.theme.fc;
        default:
            return page.theme.gb;
        }
    }

    function badgeTextColor(platformId) {
        switch (platformId) {
        case "gbc":
            return page.theme.gbcText;
        case "fc":
            return page.theme.fcText;
        default:
            return page.theme.gbText;
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        anchors.topMargin: 14
        anchors.bottomMargin: 12
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            spacing: 4

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Game Library")
                    color: page.theme.windowText
                    font.pixelSize: 20
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }

                Label {
                    Layout.fillWidth: true
                    text: page.gameCountText() + (appController.paused ? qsTr("  ·  Paused") : "")
                    color: page.theme.mutedText
                    font.pixelSize: 11
                    elide: Text.ElideRight
                }
            }

            ToolButton {
                id: linkButton

                text: qsTr("Link")
                font.pixelSize: 11
                implicitWidth: 42
                implicitHeight: 30
                enabled: !appController.library.loading
                ToolTip.visible: hovered
                ToolTip.text: page.linkSelecting
                    ? qsTr("Cancel link selection")
                    : qsTr("Select two games to play with a link cable")
                onClicked: {
                    if (page.linkSelecting) {
                        page.cancelLinkSelection();
                    } else {
                        page.beginLinkSelection("", "", 2, false);
                    }
                }
            }

            ToolButton {
                id: addButton

                text: "+"
                font.pixelSize: 18
                implicitWidth: 30
                implicitHeight: 30
                enabled: !appController.library.loading
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Add a ROM to the library")
                onClicked: page.addGameRequested()
            }

            ToolButton {
                id: refreshButton

                visible: !page.touchUi
                text: "↻"
                font.pixelSize: 15
                implicitWidth: 30
                implicitHeight: 30
                enabled: !appController.library.loading
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Rescan library folders")
                onClicked: appController.refreshLibrary()
            }

            ToolButton {
                id: moreButton

                visible: page.touchUi
                text: qsTr("More")
                font.pixelSize: 11
                implicitWidth: 52
                implicitHeight: 30
                onClicked: touchMenu.open()

                Menu {
                    id: touchMenu

                    y: moreButton.height
                    x: moreButton.width - width

                    MenuItem {
                        text: qsTr("Settings...")
                        onTriggered: page.settingsDialogRequested()
                    }

                    MenuItem {
                        text: qsTr("Refresh library")
                        enabled: !appController.library.loading
                        onTriggered: appController.refreshLibrary()
                    }

                    MenuItem {
                        text: qsTr("Open ROM...")
                        onTriggered: page.openRomRequested()
                    }

                    MenuItem {
                        text: qsTr("Infrared Link Play...")
                        enabled: !appController.library.loading
                        onTriggered: page.beginLinkSelection("", "", 2, true)
                    }

                    MenuSeparator {}

                    MenuItem {
                        text: qsTr("Exit")
                        onTriggered: Qt.quit()
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 4

            TextField {
                id: searchField

                Layout.fillWidth: true
                Layout.preferredHeight: 30
                placeholderText: qsTr("Search title, publisher, developer...")
                text: appController.library.filterText
                selectByMouse: true
                onTextEdited: appController.library.filterText = text
            }

            ToolButton {
                id: clearSearchButton

                text: "×"
                font.pixelSize: 16
                implicitWidth: 30
                implicitHeight: 30
                visible: appController.library.filterText !== ""
                onClicked: appController.library.filterText = ""
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Clear search")
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            FilterComboBox {
                id: regionFilterCombo

                filterValue: appController.library.regionFilter
                filterOptions: appController.library.regionOptions.map(function(region) {
                    return { label: region, value: region };
                })
                allLabel: qsTr("All regions")
                onSelected: function(value) {
                    appController.library.regionFilter = value;
                }
            }

            FilterComboBox {
                id: languageFilterCombo

                filterValue: appController.library.languageFilter
                filterOptions: appController.library.languageOptions.map(function(language) {
                    return { label: language, value: language };
                })
                allLabel: qsTr("All languages")
                onSelected: function(value) {
                    appController.library.languageFilter = value;
                }
            }

            FilterComboBox {
                id: statusFilterCombo

                filterValue: appController.library.statusFilter
                filterOptions: appController.library.statusOptions.map(function(status) {
                    return { label: page.statusLabel(status), value: status };
                })
                allLabel: qsTr("All statuses")
                onSelected: function(value) {
                    appController.library.statusFilter = value;
                }
            }

            ToolButton {
                id: clearFiltersButton

                text: qsTr("Clear")
                visible: appController.library.filtering
                implicitHeight: 30
                onClicked: appController.library.clearFilters()
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Clear all filters")
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 48
            visible: page.linkSelecting
            radius: 8
            color: page.theme.withAlpha(page.theme.accent, 0.10)
            border.width: 1
            border.color: page.theme.withAlpha(page.theme.accent, 0.35)

            RowLayout {
                anchors.fill: parent
                anchors.margins: 8
                spacing: 8

                Label {
                    Layout.fillWidth: true
                    text: (page.linkInfrared ? qsTr("Infrared — ") : qsTr("Link Play — "))
                        + (page.linkSelectedPaths.length === 0
                            ? qsTr("select Player 1 of %1")
                                .arg(page.linkPlayerCount)
                            : qsTr("%1 selected; select Player %2 of %3")
                                .arg(page.linkSelectedTitles[
                                    page.linkSelectedPaths.length - 1])
                                .arg(page.linkSelectedPaths.length + 1)
                                .arg(page.linkPlayerCount))
                    color: page.theme.windowText
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }

                ComboBox {
                    model: [qsTr("Link cable"), qsTr("Infrared")]
                    currentIndex: page.linkInfrared ? 1 : 0
                    implicitWidth: 104
                    enabled: page.linkSelectedPaths.length === 0
                    onActivated: page.setLinkInfrared(currentIndex === 1)
                }

                ComboBox {
                    model: [qsTr("2 players"), qsTr("4 players")]
                    currentIndex: page.linkPlayerCount === 4 ? 1 : 0
                    implicitWidth: 104
                    enabled: !page.linkInfrared
                    onActivated: page.setLinkPlayerCount(
                        currentIndex === 1 ? 4 : 2)
                }

                Button {
                    text: qsTr("Same game")
                    visible: page.linkSelectedPaths.length > 0
                    implicitHeight: 28
                    onClicked: page.sameGameLink()
                }

                Button {
                    text: qsTr("Cancel")
                    implicitHeight: 28
                    onClicked: page.cancelLinkSelection()
                }
            }
        }

        Rectangle {
            id: segmented

            property int currentIndex: 0

            Layout.fillWidth: true
            Layout.preferredHeight: 32
            radius: 8
            color: page.theme.withAlpha(page.theme.windowText, 0.06)

            RowLayout {
                anchors.fill: parent
                anchors.margins: 2
                spacing: 2

                Repeater {
                    model: appController.library.platforms

                    Rectangle {
                        id: platformTab

                        required property int index
                        required property string platformId
                        required property string name
                        required property int count

                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: 6
                        color: segmented.currentIndex === platformTab.index ? page.theme.accent : platformMouse.containsMouse ? page.theme.withAlpha(page.theme.windowText, 0.06) : "transparent"

                        Label {
                            anchors.centerIn: parent
                            text: platformTab.name + "  " + platformTab.count
                            color: segmented.currentIndex === platformTab.index ? page.theme.accentText : page.theme.mutedText
                            font.pixelSize: 12
                            font.weight: segmented.currentIndex === platformTab.index ? Font.DemiBold : Font.Normal
                        }

                        MouseArea {
                            id: platformMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: segmented.currentIndex = platformTab.index
                        }

                        Accessible.role: Accessible.RadioButton
                        Accessible.name: qsTr("%1 games").arg(platformTab.name)
                        Accessible.checked: segmented.currentIndex === platformTab.index
                        Accessible.onPressAction: segmented.currentIndex = platformTab.index
                    }
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            StackLayout {
                anchors.fill: parent
                currentIndex: segmented.currentIndex

                Repeater {
                    model: appController.library.platforms

                    Item {
                        id: platformPage

                        required property string platformId
                        required property string name
                        required property var games

                        ListView {
                            id: platformList
                            anchors.fill: parent
                            clip: true
                            spacing: 8
                            topMargin: 2
                            bottomMargin: 2
                            model: platformPage.games
                            delegate: gameDelegate
                            ScrollBar.vertical: ScrollBar {}
                        }

                        EmptyLibrary {
                            anchors.centerIn: parent
                            width: Math.min(parent.width, 300)
                            height: implicitHeight
                            visible: !appController.library.loading && platformList.count === 0
                            filtering: appController.library.filtering
                            theme: page.theme
                            platformName: platformPage.name
                            onAddRequested: page.addGameRequested()
                            onSettingsRequested: page.settingsRequested(platformPage.platformId)
                        }
                    }
                }
            }

            Rectangle {
                anchors.fill: parent
                visible: appController.library.loading
                color: page.theme.withAlpha(page.theme.window, 0.88)
                z: 10

                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 8

                    BusyIndicator {
                        Layout.alignment: Qt.AlignHCenter
                        running: appController.library.loading
                    }

                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("Scanning game library...")
                        color: page.theme.windowText
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                    }

                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("Reading cartridge headers and checksums.")
                        color: page.theme.mutedText
                        font.pixelSize: 10
                    }
                }
            }
        }
    }

    Component {
        id: gameDelegate

        ItemDelegate {
            id: row

            width: ListView.view ? ListView.view.width : 0
            height: 60
            leftPadding: 12
            rightPadding: 6
            topPadding: 8
            bottomPadding: 8
            hoverEnabled: true
            opacity: model.missing ? 0.7 : 1.0

            background: Rectangle {
                radius: 10
                color: row.hovered ? page.theme.cardHover : page.theme.card
                border.width: 1
                border.color: row.hovered ? page.theme.withAlpha(page.theme.highlight, 0.45) : page.theme.border

                Behavior on color {
                    ColorAnimation {
                        duration: 120
                    }
                }
            }

            onClicked: {
                if (model.missing) {
                    return;
                }
                if (page.linkSelecting
                    && page.chooseLinkGame(model.path, model.title)) {
                    return;
                }
                appController.openGame(model.path);
            }

            contentItem: RowLayout {
                spacing: 10

                Rectangle {
                    Layout.preferredWidth: 40
                    Layout.preferredHeight: 22
                    radius: 5
                    color: page.badgeColor(model.platformId)

                    Label {
                        anchors.centerIn: parent
                        text: model.platform
                        color: page.badgeTextColor(model.platformId)
                        font.pixelSize: 10
                        font.bold: true
                        font.letterSpacing: 0.5
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Label {
                            Layout.fillWidth: true
                            text: model.title
                            color: page.theme.windowText
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }

                        Rectangle {
                            id: runningBadge

                            visible: appController.hasGame
                                && model.path === appController.currentGamePath
                            Layout.alignment: Qt.AlignVCenter
                            implicitWidth: runningBadgeLabel.implicitWidth + 12
                            implicitHeight: 18
                            radius: 9
                            color: appController.paused ? page.theme.warning : page.theme.gb

                            Label {
                                id: runningBadgeLabel

                                anchors.centerIn: parent
                                text: appController.paused ? qsTr("Paused") : qsTr("Running")
                                color: appController.paused ? "#1b1b1b" : page.theme.gbText
                                font.pixelSize: 9
                                font.weight: Font.DemiBold
                            }
                        }

                        Rectangle {
                            id: statusBadge

                            visible: model.status !== "" && model.status !== "unknown"
                                && page.statusLabel(model.status) !== ""
                            Layout.alignment: Qt.AlignVCenter
                            implicitWidth: statusBadgeLabel.implicitWidth + 12
                            implicitHeight: 18
                            radius: 9
                            color: page.statusColor(model.status)

                            Label {
                                id: statusBadgeLabel

                                anchors.centerIn: parent
                                text: page.statusLabel(model.status)
                                color: page.statusTextColor(model.status)
                                font.pixelSize: 9
                                font.weight: Font.DemiBold
                            }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        text: model.missing
                            ? qsTr("File missing")
                            : model.publisher + "  ·  " + model.region
                                + (model.languages ? "  ·  " + model.languages : "")
                        color: model.missing ? page.theme.warning : page.theme.mutedText
                        font.pixelSize: 11
                        elide: Text.ElideRight
                    }
                }

                ToolButton {
                    id: rowMenuButton

                    text: "⋯"
                    implicitWidth: 28
                    implicitHeight: 28
                    opacity: row.hovered ? 1.0 : 0.55
                    onClicked: rowMenu.popup()
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("More actions")

                    Menu {
                        id: rowMenu

                        MenuItem {
                            text: qsTr("Link Play...")
                            enabled: !model.missing
                            onTriggered: page.beginLinkSelection(model.path, model.title, 2, false)
                        }

                        MenuItem {
                            text: qsTr("Infrared Link Play...")
                            enabled: !model.missing
                            onTriggered: page.beginLinkSelection(model.path, model.title, 2, true)
                        }

                        MenuItem {
                            text: qsTr("Save data...")
                            enabled: !model.missing
                            onTriggered: page.saveDataRequested(model.path, model.title)
                        }

                        MenuSeparator {}

                        MenuItem {
                            text: qsTr("Game information")
                            onTriggered: {
                                infoDialog.game = {
                                    title: model.title,
                                    databaseName: model.databaseName,
                                    archiveEntry: model.archiveEntry,
                                    developer: model.developer,
                                    publisher: model.publisher,
                                    region: model.region,
                                    languages: model.languages,
                                    languagesInferred: model.languagesInferred,
                                    year: model.year,
                                    genre: model.genre,
                                    serial: model.serial,
                                    status: model.status,
                                    crc32: model.crc32,
                                    sha1: model.sha1
                                };
                                infoDialog.open();
                            }
                        }

                        MenuSeparator {}

                        MenuItem {
                            text: qsTr("Remove from library")
                            onTriggered: appController.removeGame(model.path)
                        }
                    }
                }
            }
        }
    }

    Dialog {
        id: infoDialog

        property var game: null

        anchors.centerIn: Overlay.overlay
        modal: true
        padding: 16
        width: Math.min(500, page.width - 40)
        title: game ? game.title : qsTr("Game information")
        standardButtons: Dialog.Close

        function rows() {
            if (!game) {
                return [];
            }
            const status = !game.status || game.status === "unknown"
                ? qsTr("Not in database")
                : page.statusLabel(game.status);
            const languages = game.languages
                ? game.languages + (game.languagesInferred ? qsTr(" (inferred)") : "")
                : qsTr("Unknown");
            const rows = [
                {
                    label: qsTr("Database name"),
                    value: game.databaseName || qsTr("Not in database")
                },
                {
                    label: qsTr("Developer"),
                    value: game.developer || qsTr("Unknown")
                },
                {
                    label: qsTr("Publisher"),
                    value: game.publisher || qsTr("Unknown")
                },
                {
                    label: qsTr("Region"),
                    value: game.region || qsTr("Unknown")
                },
                {
                    label: qsTr("Languages"),
                    value: languages
                },
                {
                    label: qsTr("Release year"),
                    value: game.year > 0 ? String(game.year) : qsTr("Unknown")
                },
                {
                    label: qsTr("Genre"),
                    value: game.genre || qsTr("Unknown")
                },
                {
                    label: qsTr("Serial"),
                    value: game.serial || qsTr("Unknown")
                },
                {
                    label: qsTr("Status"),
                    value: status
                },
                {
                    label: qsTr("CRC32"),
                    value: game.crc32 || qsTr("Unknown")
                },
                {
                    label: qsTr("SHA-1"),
                    value: game.sha1 || qsTr("Unknown")
                }
            ];
            if (game.archiveEntry) {
                rows.splice(1, 0, {
                    label: qsTr("Archive entry"),
                    value: game.archiveEntry
                });
            }
            return rows;
        }

        contentItem: ColumnLayout {
            spacing: 6

            Repeater {
                model: infoDialog.rows()

                delegate: RowLayout {
                    required property var modelData

                    Layout.fillWidth: true
                    spacing: 10

                    Label {
                        Layout.preferredWidth: 96
                        text: modelData.label
                        color: page.theme.mutedText
                        font.pixelSize: 11
                    }

                    Label {
                        Layout.fillWidth: true
                        text: modelData.value
                        color: page.theme.windowText
                        font.pixelSize: 11
                        wrapMode: Text.WrapAnywhere
                    }
                }
            }

            Label {
                Layout.fillWidth: true
                Layout.topMargin: 4
                text: qsTr("Metadata: %1 · %2 entries")
                    .arg(appController.library.databaseSource)
                    .arg(appController.library.databaseCount)
                color: page.theme.mutedText
                font.pixelSize: 10
                wrapMode: Text.Wrap
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("Source: No-Intro via libretro-database · CC BY-SA 4.0\n%1")
                    .arg(appController.library.databaseLicenseUrl
                        || "https://creativecommons.org/licenses/by-sa/4.0/")
                color: page.theme.faintText
                font.pixelSize: 10
                wrapMode: Text.Wrap
            }
        }
    }
}
