import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Andub

// "Дивитись разом": create a room, copy its link, leave it
T.Popup {
    id: popup
    padding: 18
    implicitWidth: 360
    implicitHeight: body.implicitHeight + topPadding + bottomPadding
    modal: false
    focus: true
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside

    enter: Transition {
        ParallelAnimation {
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.durFast }
            NumberAnimation { property: "scale"; from: 0.96; to: 1; duration: Theme.durMed; easing.type: Easing.OutCubic }
        }
    }
    exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Theme.durFast } }

    background: Rectangle {
        radius: Theme.radiusXl
        color: Theme.dark ? Theme.surfaceHi : Theme.surface
        border.width: 1
        border.color: Theme.lineStrong
        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons }
    }

    contentItem: ColumnLayout {
        id: body
        spacing: 10

        RowLayout {
            spacing: 10
            Icon { name: "users"; size: 20; color: Theme.accent }
            Text {
                Layout.fillWidth: true
                text: "Дивитись разом"
                color: Theme.text
                font.pixelSize: Theme.fontLg
                font.weight: Font.Bold
            }
        }

        Text {
            Layout.fillWidth: true
            visible: !WatchParty.active
            text: "Кожен, хто відкриє посилання, побачить ту саму серію з того ж місця. Пауза, перемотка й перемикання серій діють для всіх."
            color: Theme.textMuted
            font.pixelSize: Theme.fontSm
            wrapMode: Text.Wrap
            lineHeight: 1.15
        }
        AppButton {
            visible: !WatchParty.active
            Layout.topMargin: 4
            kind: "primary"
            iconName: "link"
            text: "Створити кімнату"
            onClicked: WatchParty.createRoom()
        }

        AppTextField {
            Layout.fillWidth: true
            Layout.topMargin: 2
            text: Settings.partyName
            hint: "Ваше ім'я для інших глядачів"
            maximumLength: 24
            onEditingFinished: Settings.partyName = text
        }

        PartyStatus { visible: WatchParty.active; Layout.fillWidth: true }

        Rectangle {
            visible: WatchParty.active
            Layout.fillWidth: true
            Layout.topMargin: 2
            implicitHeight: 38
            radius: Theme.radius
            color: Theme.dark ? Theme.surfaceHi2 : Theme.surfaceHi
            border.width: 1
            border.color: Theme.line
            Text {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                verticalAlignment: Text.AlignVCenter
                text: WatchParty.link
                color: Theme.textMuted
                font.pixelSize: Theme.fontSm
                elide: Text.ElideMiddle
            }
        }
        RowLayout {
            visible: WatchParty.active
            spacing: 8
            AppButton {
                kind: "primary"
                compact: true
                iconName: "copy"
                text: "Скопіювати посилання"
                onClicked: WatchParty.copyLink()
            }
            AppButton {
                kind: "ghost"
                compact: true
                iconName: "sign-out"
                text: "Вийти"
                onClicked: { WatchParty.leave(); popup.close() }
            }
        }
    }
}
