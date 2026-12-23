import QtQuick
import Andub

// Controls of the mini-player: drag to move, edges to resize, double click to go back
Item {
    id: root
    required property MpvPlayer player
    property string title
    property string skipText
    property bool canSkip: false
    signal togglePause()
    signal expand()
    signal closeRequested()
    signal skip()
    signal seekRequested(real seconds)
    signal volumeStep(int delta)

    readonly property bool shown: area.containsMouse || overlayHover.hovered || player.paused
    readonly property int edge: 7

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        property int edges: 0
        property point pressed
        function edgesAt(x, y) {
            return (x < root.edge ? Qt.LeftEdge : x > width - root.edge ? Qt.RightEdge : 0)
                 | (y < root.edge ? Qt.TopEdge : y > height - root.edge ? Qt.BottomEdge : 0)
        }
        cursorShape: {
            const l = edges & Qt.LeftEdge, r = edges & Qt.RightEdge, t = edges & Qt.TopEdge, b = edges & Qt.BottomEdge
            if ((l && t) || (r && b)) return Qt.SizeFDiagCursor
            if ((r && t) || (l && b)) return Qt.SizeBDiagCursor
            return l || r ? Qt.SizeHorCursor : t || b ? Qt.SizeVerCursor : Qt.ArrowCursor
        }
        onPressed: e => {
            pressed = Qt.point(e.x, e.y)
            const at = edgesAt(e.x, e.y)
            if (at) root.Window.window.startSystemResize(at)
        }
        onPositionChanged: e => {
            if (!containsPress) edges = edgesAt(e.x, e.y)
            else if (!edges && Math.abs(e.x - pressed.x) + Math.abs(e.y - pressed.y) > 4) root.Window.window.startSystemMove()
        }
        onDoubleClicked: root.expand()
        onWheel: w => root.volumeStep(w.angleDelta.y > 0 ? 5 : -5)
    }

    Item {
        id: overlay
        anchors.fill: parent
        opacity: root.shown ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: Theme.durMed } }
        HoverHandler { id: overlayHover }

        Rectangle {
            width: parent.width
            height: 64
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.rgba(0, 0, 0, 0.75) }
                GradientStop { position: 1; color: "transparent" }
            }
        }
        Text {
            anchors.left: parent.left
            anchors.right: buttons.left
            anchors.leftMargin: 12
            anchors.rightMargin: 8
            anchors.verticalCenter: buttons.verticalCenter
            text: root.title
            textFormat: Text.PlainText
            color: "#ffffff"
            font.pixelSize: Theme.fontSm
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }
        Row {
            id: buttons
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 6
            IconButton { size: 32; iconSize: 17; iconName: "corners-out"; iconColor: "#ffffff"; hoverColor: Qt.rgba(1, 1, 1, 0.16); tip: "Повернути у вікно"; onClicked: root.expand() }
            IconButton { size: 32; iconSize: 15; iconName: "x"; iconColor: "#ffffff"; hoverColor: Qt.rgba(1, 1, 1, 0.16); tip: "Закрити плеєр"; onClicked: root.closeRequested() }
        }
        Rectangle {
            anchors.centerIn: parent
            width: 56
            height: 56
            radius: 28
            visible: !root.player.buffering
            color: Qt.rgba(0, 0, 0, 0.55)
            IconButton {
                anchors.centerIn: parent
                size: 56
                iconSize: 26
                iconName: root.player.paused ? "play-fill" : "pause-fill"
                iconColor: "#ffffff"
                hoverColor: Qt.rgba(1, 1, 1, 0.12)
                onClicked: root.togglePause()
            }
        }
        SeekBar {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            anchors.bottomMargin: 10
            position: root.player.position
            duration: root.player.duration
            buffered: root.player.buffered
            onSeekRequested: s => root.seekRequested(s)
        }
    }
    AppButton {
        visible: root.canSkip
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: 14
        anchors.bottomMargin: 42
        compact: true
        text: root.skipText
        onClicked: root.skip()
    }
}
