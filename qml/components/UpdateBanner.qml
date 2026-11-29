import QtQuick
import QtQuick.Layouts
import Andub

// Bottom-right card once a new version is downloaded (or only available)
Rectangle {
    id: root
    property bool dismissed: false
    readonly property bool ready: Updater.state === "ready"
    visible: !dismissed && (ready || (Updater.state === "available" && Updater.automatic))
    width: 360
    height: content.implicitHeight + 28
    radius: Theme.radiusXl
    color: Theme.dark ? Theme.surfaceHi : Theme.surface
    border.width: 1
    border.color: Theme.lineStrong

    ColumnLayout {
        id: content
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 14
        spacing: 8
        Text {
            text: "Доступна версія " + Updater.version
            color: Theme.text
            font.pixelSize: Theme.fontMd
            font.weight: Font.Bold
        }
        Text {
            Layout.fillWidth: true
            text: root.ready ? "Завантажено й перевірено. Andub закриється, оновиться і відкриється знову."
                             : "Завантажте її зі сторінки релізу."
            color: Theme.textMuted
            font.pixelSize: Theme.fontSm
            wrapMode: Text.Wrap
        }
        RowLayout {
            Layout.topMargin: 4
            spacing: 8
            AppButton {
                compact: true
                kind: "primary"
                text: root.ready ? "Оновити й перезапустити" : "Відкрити сторінку"
                onClicked: root.ready ? Updater.apply() : Updater.openPage()
            }
            AppButton {
                compact: true
                kind: "ghost"
                text: "Пізніше"
                onClicked: root.dismissed = true
            }
        }
    }
}
