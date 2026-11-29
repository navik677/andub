import QtQuick
import QtQuick.Effects
import Andub

// Poster image clipped to rounded corners, fading in once decoded.
Item {
    id: root
    property url source
    property real radius: Theme.radiusLg
    property size sourceSize: Qt.size(width * 2, height * 2)
    readonly property bool ready: img.status === Image.Ready
    property int retries: 0
    onSourceChanged: retries = 0

    Image {
        id: img
        anchors.fill: parent
        // The query only makes the URL new for Image; PosterProvider drops it
        source: root.retries > 0 && root.source.toString() !== "" ? root.source + "?retry=" + root.retries : root.source
        onStatusChanged: if (status === Image.Error && root.retries < 2) retryTimer.start()
        sourceSize: root.sourceSize
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        cache: true
        visible: false
    }
    Timer {
        id: retryTimer
        interval: 2500 * (root.retries + 1)
        onTriggered: ++root.retries
    }
    Rectangle {
        id: mask
        anchors.fill: parent
        radius: root.radius
        visible: false
        layer.enabled: true
        antialiasing: true
    }
    MultiEffect {
        anchors.fill: parent
        source: img
        maskEnabled: true
        maskSource: mask
        maskThresholdMin: 0.5
        maskSpreadAtMin: 1.0
        opacity: root.ready ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.durSlow; easing.type: Easing.OutCubic } }
    }
}
