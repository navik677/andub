import QtQuick
import QtQuick.Layouts
import Andub

// Over the video while watching together: messages that fade by themselves, a
// field to write one, reactions that fly up the right side.
Item {
    id: root
    property real bottomInset: 40   // what the player's own bar covers
    property bool interactive: true
    property bool opened: false
    signal closed()

    function open() {
        if (!WatchParty.active || !interactive) return
        opened = true
        field.forceActiveFocus()
    }
    function close() {
        if (!opened) return
        opened = false
        field.clear()
        root.closed()
    }
    onInteractiveChanged: if (!interactive) close()

    ListModel { id: messages }
    Connections {
        target: WatchParty
        function onChatReceived(name, text, own) {
            messages.append({ name: name, body: text, own: own, at: Date.now() })
            if (messages.count > 30) messages.remove(0)
            clock.now = Date.now()
        }
        function onReactionReceived(name, emoji) {
            flying.createObject(root, { emoji: emoji, name: name })
        }
        function onActiveChanged() { if (!WatchParty.active) { root.close(); messages.clear() } }
    }
    Timer {
        id: clock
        property double now: 0
        interval: 500
        repeat: true
        running: messages.count > 0
        onTriggered: now = Date.now()
    }

    ColumnLayout {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.leftMargin: 22
        anchors.bottomMargin: root.bottomInset
        width: Math.min(380, root.width - 44)
        spacing: 6

        // While writing the last messages stay; otherwise each shows for 8 s
        Repeater {
            model: messages
            Rectangle {
                id: bubble
                required property int index
                required property string name
                required property string body
                required property bool own
                required property double at
                readonly property bool shown: index >= messages.count - (root.opened ? 8 : 4) && (root.opened || clock.now - at < 8000)
                visible: opacity > 0
                opacity: shown ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: Theme.durMed } }
                Layout.preferredWidth: Math.min(line.implicitWidth + 24, parent.width)
                Layout.preferredHeight: line.implicitHeight + 14
                radius: Theme.radiusLg
                color: Qt.rgba(0.06, 0.06, 0.07, 0.8)
                Text {
                    id: line
                    x: 12
                    y: 7
                    width: Math.min(implicitWidth, bubble.parent.width - 24)
                    // The text is someone else's: escaped, only the name is made bold
                    textFormat: Text.StyledText
                    text: "<b>" + root.escaped(bubble.name) + "</b>&nbsp; " + root.escaped(bubble.body)
                    color: "#f2f2f4"
                    font.pixelSize: Theme.fontMd
                    wrapMode: Text.Wrap
                }
            }
        }

        FocusScope {
            Layout.fillWidth: true
            Layout.preferredHeight: 82
            visible: root.opened
            // Arrows, letters and the like must not reach the player's keys
            Keys.onPressed: event => event.accepted = true
            Row {
                spacing: 4
                Repeater {
                    model: WatchParty.reactions
                    Rectangle {
                        required property string modelData
                        width: 40
                        height: 36
                        radius: Theme.radius
                        color: tapHover.hovered ? Qt.rgba(1, 1, 1, 0.22) : Qt.rgba(0.06, 0.06, 0.07, 0.8)
                        Text { anchors.centerIn: parent; text: modelData; font.family: "Segoe UI Emoji"; font.pixelSize: 20 }
                        HoverHandler { id: tapHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: WatchParty.react(modelData) }
                    }
                }
            }
            AppTextField {
                id: field
                y: 42
                width: parent.width
                height: 38
                onVideo: true
                focus: true
                maximumLength: 300
                hint: "Повідомлення, Enter щоб надіслати"
                onAccepted: { if (text.trim() !== "") { WatchParty.say(text); clear() } else root.close() }
                Keys.onEscapePressed: root.close()
            }
        }
    }

    function escaped(s) {
        return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
    }

    Component {
        id: flying
        Column {
            id: fly
            property string emoji
            property string name
            readonly property real drift: Math.random() * 60 - 30
            x: root.width - 110 + drift
            y: root.height - 150
            Text { anchors.horizontalCenter: parent.horizontalCenter; text: fly.emoji; font.family: "Segoe UI Emoji"; font.pixelSize: 40 }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: text !== ""
                text: fly.name
                textFormat: Text.PlainText
                color: "#ffffff"
                style: Text.Outline
                styleColor: Qt.rgba(0, 0, 0, 0.6)
                font.pixelSize: Theme.fontXs
                font.weight: Font.Bold
            }
            ParallelAnimation {
                running: true
                NumberAnimation { target: fly; property: "y"; to: root.height * 0.35; duration: 2600; easing.type: Easing.OutCubic }
                SequentialAnimation {
                    PauseAnimation { duration: 1700 }
                    NumberAnimation { target: fly; property: "opacity"; to: 0; duration: 900 }
                }
                onFinished: fly.destroy()
            }
        }
    }
}
