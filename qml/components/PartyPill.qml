import QtQuick
import QtQuick.Layouts
import Andub

// Outside the player: the room is still there, and what it is waiting for
Rectangle {
    id: root
    visible: WatchParty.active
    width: Math.min(row.implicitWidth + 28, parent ? parent.width - 32 : 600)
    height: 48
    radius: 24
    color: Theme.dark ? Theme.surfaceHi : Theme.surface
    border.width: 1
    border.color: Theme.lineStrong

    RowLayout {
        id: row
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 16
        anchors.rightMargin: 8
        spacing: 10
        Icon { name: "users"; size: 18; color: Theme.accent }
        Text {
            Layout.fillWidth: true
            text: !WatchParty.connected ? "Підключення до кімнати…"
                  : !WatchParty.synced ? "Ви в кімнаті. Серія відкриється, щойно хтось її ввімкне"
                  : WatchParty.others > 0 ? "Спільний перегляд: ви та ще " + WatchParty.others
                  : "Спільний перегляд: поки що ви самі"
            color: Theme.text
            font.pixelSize: Theme.fontSm
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }
        IconButton { size: 32; iconSize: 16; iconName: "copy"; tip: "Скопіювати посилання"; onClicked: WatchParty.copyLink() }
        IconButton { size: 32; iconSize: 16; iconName: "sign-out"; tip: "Вийти з кімнати"; onClicked: WatchParty.leave() }
    }
}
