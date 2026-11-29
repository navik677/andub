import QtQuick
import QtQuick.Layouts
import Andub

// Titled horizontal row of wide cards: poster, title, where to continue.
ColumnLayout {
    id: root
    property string title
    property var model: []
    property bool resumable: true    // clicking continues playback, else opens the title
    signal picked(string key)
    signal removed(string key)

    spacing: 10
    visible: model.length > 0

    RowLayout {
        Layout.fillWidth: true
        Text {
            text: root.title
            color: Theme.text
            font.pixelSize: Theme.fontXl
            font.weight: Font.Bold
        }
        Item { Layout.fillWidth: true }
        IconButton {
            visible: list.contentWidth > list.width
            enabled: !list.atXBeginning
            size: 32; iconSize: 17
            iconName: "arrow-left"
            onClicked: list.scrollBy(-1)
        }
        IconButton {
            visible: list.contentWidth > list.width
            enabled: !list.atXEnd
            size: 32; iconSize: 17
            iconName: "arrow-right"
            onClicked: list.scrollBy(1)
        }
    }

    ListView {
        id: list
        Layout.fillWidth: true
        Layout.preferredHeight: 104
        orientation: ListView.Horizontal
        spacing: 14
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: root.model

        function scrollBy(dir) {
            slide.to = Math.max(0, Math.min(contentWidth - width, contentX + dir * (width - 120)))
            slide.restart()
        }
        NumberAnimation { id: slide; target: list; property: "contentX"; duration: Theme.durSlow; easing.type: Easing.OutCubic }

        delegate: Rectangle {
            id: card
            required property var modelData
            width: 300
            height: 104
            radius: Theme.radiusLg
            color: hover.hovered ? Theme.surfaceHi : Theme.surface
            border.width: 1
            border.color: hover.hovered ? Theme.lineStrong : Theme.line
            Behavior on color { ColorAnimation { duration: Theme.durFast } }

            RoundedImage {
                id: cover
                x: 6; y: 6
                width: 64; height: 92
                radius: Theme.radiusSm
                source: Theme.poster(card.modelData.poster)
                Rectangle {
                    anchors.fill: parent
                    radius: Theme.radiusSm
                    color: Qt.rgba(0, 0, 0, 0.45)
                    opacity: root.resumable && hover.hovered ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: Theme.durFast } }
                    Icon { anchors.centerIn: parent; name: "play-fill"; size: 24; color: "#ffffff" }
                }
            }
            Column {
                anchors.left: cover.right
                anchors.leftMargin: 12
                anchors.right: parent.right
                anchors.rightMargin: 34
                anchors.verticalCenter: parent.verticalCenter
                spacing: 5
                Text {
                    width: parent.width
                    text: card.modelData.title
                    color: Theme.text
                    font.pixelSize: Theme.fontMd
                    font.weight: Font.DemiBold
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
                Text {
                    width: parent.width
                    text: {
                        const m = card.modelData
                        if (!root.resumable) return m.total > 1 ? "Переглянуто · " + m.total + " серій" : "Переглянуто"
                        if (m.next) return "Наступний сезон"
                        const at = m.position > 0 ? " · " + Theme.formatTime(m.position) : ""
                        return "Серія " + m.episode + at
                    }
                    color: card.modelData.next ? Theme.accent : Theme.textMuted
                    font.pixelSize: Theme.fontSm
                    font.weight: card.modelData.next ? Font.DemiBold : Font.Normal
                    elide: Text.ElideRight
                }
                Text {
                    width: parent.width
                    text: card.modelData.providerName
                    color: Theme.textFaint
                    font.pixelSize: Theme.fontXs
                    elide: Text.ElideRight
                }
            }
            // How far into the episode
            Rectangle {
                visible: root.resumable && card.modelData.fraction > 0
                x: 82
                width: parent.width - 96
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 8
                height: 3
                radius: 1.5
                color: Theme.surfaceHi2
                Rectangle {
                    width: parent.width * Math.min(1, card.modelData.fraction)
                    height: parent.height
                    radius: parent.radius
                    color: Theme.accent
                }
            }
            HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: if (!removeButton.hovered) root.picked(card.modelData.key) }
            IconButton {
                id: removeButton
                visible: hover.hovered
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 4
                size: 26; iconSize: 12
                iconName: "x"
                iconColor: Theme.textMuted
                tip: "Прибрати з рядка"
                onClicked: root.removed(card.modelData.key)
            }
        }
    }
}
