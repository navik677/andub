import QtQuick
import QtQuick.Templates as T
import Andub

// Single-line text field in the app's style
T.TextField {
    id: field
    property string hint          // shown while empty
    property bool onVideo: false  // over the player: always dark

    implicitWidth: 230
    implicitHeight: 36
    leftPadding: 12
    rightPadding: 12
    color: onVideo ? "#f2f2f4" : Theme.text
    selectionColor: Theme.accentSoft
    selectedTextColor: color
    font.pixelSize: Theme.fontSm + 1
    verticalAlignment: TextInput.AlignVCenter
    selectByMouse: true
    background: Rectangle {
        radius: Theme.radius
        color: field.onVideo ? Qt.rgba(0.06, 0.06, 0.07, 0.85) : Theme.dark ? Theme.surfaceHi : Theme.surface
        border.width: field.activeFocus ? 1.5 : 1
        border.color: field.activeFocus ? Theme.accent : field.onVideo ? Qt.rgba(1, 1, 1, 0.2) : Theme.lineStrong
        Text {
            x: field.leftPadding
            anchors.verticalCenter: parent.verticalCenter
            visible: field.text.length === 0
            text: field.hint
            color: field.onVideo ? Qt.rgba(1, 1, 1, 0.5) : Theme.textFaint
            font: field.font
        }
    }
}
