import QtQuick
import QtQuick.Effects
import Andub

// Poster image clipped to rounded corners, fading in once decoded.
Item {
    id: root
    property url source
    property real radius: Theme.radiusLg
    // In steps, so that resizing the window doesn't decode the image at every pixel
    property size sourceSize: Qt.size(Math.ceil(width / 32) * 64, Math.ceil(height / 32) * 64)
    // Stays true while the same image is decoded again for another size
    readonly property bool ready: img.status === Image.Ready || (shown && img.status === Image.Loading)
    property bool shown: false
    property int retries: 0
    onSourceChanged: { retries = 0; shown = img.status === Image.Ready && img.source === source }

    Image {
        id: img
        anchors.fill: parent
        // The query only makes the URL new for Image; PosterProvider drops it
        source: root.retries > 0 && root.source.toString() !== "" ? root.source + "?retry=" + root.retries : root.source
        onStatusChanged: {
            if (status === Image.Ready) root.shown = true
            else if (status === Image.Error && root.retries < 2) retryTimer.start()
        }
        retainWhileLoading: true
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
        Behavior on opacity { enabled: root.ready; NumberAnimation { duration: Theme.durSlow; easing.type: Easing.OutCubic } }
    }
}
