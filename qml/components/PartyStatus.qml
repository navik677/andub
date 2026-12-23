import QtQuick
import QtQuick.Layouts
import Andub

// One line about the room: connection, who else is in it
RowLayout {
    spacing: 8
    readonly property string text: !WatchParty.connected ? "Підключення до кімнати…"
                                   : WatchParty.others > 0 ? "З вами: " + WatchParty.names.join(", ")
                                   : "Поки що ви тут самі. Надішліть посилання друзям"
    Rectangle {
        width: 8
        height: 8
        radius: 4
        color: !WatchParty.connected ? Theme.textFaint : (WatchParty.others > 0 ? "#3ecf6e" : Theme.accent)
    }
    Text {
        Layout.fillWidth: true
        text: parent.text
        textFormat: Text.PlainText   // names come from other people
        color: Theme.text
        font.pixelSize: Theme.fontSm
        font.weight: Font.DemiBold
        wrapMode: Text.Wrap
    }
}
