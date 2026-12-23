import QtQuick
import QtQuick.Layouts
import Andub

// Full-window embedded player with auto-hiding controls.
Rectangle {
    id: page
    required property PlayerSession session
    signal closed()
    property bool mini: false          // the window is the small one above the others
    signal miniRequested(bool on)
    signal openNextSeason(string key)
    // Played the last episode to its end
    property bool finished: false
    readonly property var nextSeason: Recent.revision >= 0 ? Recent.nextFor(session.key) : ({})

    color: "black"
    focus: true

    property alias mpvPlayer: mpv
    property bool fullscreen: false
    property int restoreVisibility: Window.Windowed
    readonly property bool menusOpen: upscaleMenu.opened || episodeMenu.opened || partySheet.opened
                                       || speedMenu.opened || qualityMenu.opened || chat.opened
    property bool controlsVisible: true
    readonly property bool showControls: controlsVisible || mpv.paused || menusOpen || seekBar.dragging
                                         || session.resolving || session.error !== ""

    // Episode the loaded video belongs to (session.index moves first on a switch)
    property int playingIndex: -1
    function savePosition() {
        if (playingIndex >= 0 && mpv.hasMedia && mpv.duration > 0)
            session.reportPosition(playingIndex, mpv.position, mpv.duration)
    }

    // Watching together (WatchParty). remote: the room's state, kept until the
    // video it is about has loaded; remoteAt: when it arrived.
    property var remote: null
    property double remoteAt: 0
    function remotePosition() {
        return remote.paused ? remote.position : remote.position + (Date.now() - remoteAt) / 1000 * (remote.speed || 1)
    }
    // Paused by someone, not merely holding on until everyone's video is there
    readonly property bool roomPaused: mpv.paused && !held
    function share(action, position) {
        if (!WatchParty.active || playingIndex < 0) return
        if (position === undefined && mpv.duration <= 0) return // still opening: no position to give
        WatchParty.share(session, playingIndex, position === undefined ? mpv.position : position, roomPaused, mpv.speed, action || "")
    }
    function openParty() { partySheet.open() }   // DevDriver
    readonly property alias partyChat: chat       // DevDriver
    function togglePause() {
        if (held) { // tired of waiting: go on without them
            ignoreWait = WatchParty.waitingFor !== ""
            stall.finish()
            release()
        } else {
            mpv.togglePause()
        }
        osd.show(mpv.paused ? "Пауза" : "Відтворення")
        share(mpv.paused ? "pause" : "play")
    }

    // ---- The room waits while somebody's video loads. held: paused for that
    // reason only, so it is not a pause for the others.
    property bool held: false
    property bool ignoreWait: false
    readonly property bool loaded: mpv.hasMedia && mpv.duration > 0 && !session.resolving && playingIndex === session.index
    property bool debugStall: false   // DevDriver
    function hold() {
        if (held || !loaded || mpv.paused) return
        held = true
        mpv.paused = true
    }
    function release() {
        if (!held) return
        held = false
        mpv.paused = false
    }
    function checkWait() {
        if (WatchParty.waitingFor === "") {
            ignoreWait = false
            if (!stall.waiting) release()
        } else if (!ignoreWait) {
            hold()
        }
    }
    onLoadedChanged: checkWait()
    // Notices that this copy has stalled. mpv doesn't say so by itself (its
    // cache-pause is off), so: it should be playing, but the position stands.
    Timer {
        id: stall
        property bool waiting: false
        property real last: -1
        property int still: 0
        property int waited: 0
        interval: 500
        repeat: true
        running: WatchParty.active && (waiting || (WatchParty.others > 0 && WatchParty.synced))
        onRunningChanged: { still = 0; last = -1 }
        function finish() {
            if (!waiting) return
            waiting = false
            still = 0
            WatchParty.setWaiting(false, mpv.position)
        }
        onTriggered: {
            if (!waiting) {
                const moved = page.loaded && !page.debugStall && Math.abs(mpv.position - last) > 0.05
                last = mpv.position
                const idle = page.loaded && (mpv.paused || mpv.duration - mpv.position < 1)
                still = moved || idle || page.session.error !== "" ? 0 : still + interval
                if (still < 1500) return
                waiting = true
                waited = 0
                WatchParty.setWaiting(true, mpv.position)
                page.hold()
                return
            }
            page.hold()   // once it has loaded: it starts together with the rest
            waited += interval
            const ready = page.loaded && !mpv.buffering && !page.debugStall
                          && (mpv.buffered - mpv.position > 3 || mpv.buffered > mpv.duration - 2)
            if (ready || waited > 25000 || page.session.error !== "") {
                finish()
                page.checkWait()
            }
        }
    }

    // "Оля: пауза", or "Пауза в кімнаті" when they gave no name
    function said(s, action, plain) { return s.by ? s.by + ": " + action : plain }
    function applyRemote(s) {
        if (s.index !== session.index) {
            remote = s
            remoteAt = Date.now()
            osd.show(said(s, "інша серія", "Кімната перейшла на іншу серію"), 1800)
            session.start(s.index)
            return
        }
        // Still opening the episode: done when it has loaded
        if (playingIndex !== s.index || session.resolving || !mpv.hasMedia || mpv.duration <= 0) {
            remote = s
            remoteAt = Date.now()
            return
        }
        remote = null
        if (s.speed && mpv.speed !== s.speed) {
            mpv.speed = s.speed
            osd.show(said(s, "швидкість " + speedLabel(s.speed), "Швидкість у кімнаті " + speedLabel(s.speed)))
        }
        if (roomPaused !== s.paused) {
            held = false
            mpv.paused = s.paused
            osd.show(s.paused ? said(s, "пауза", "Пауза в кімнаті") : said(s, "відтворення", "Відтворення в кімнаті"), 1600)
            checkWait()
        }
        // On pause the frame can be exact; while playing every seek buffers a
        // little, so small gaps are left alone (and never judged mid-buffering)
        const gap = Math.abs(mpv.position - s.position)
        // While holding on only a real seek counts; the rest is settled by waitOver
        if (held && s.action !== "seek") return
        if (s.paused ? gap > 0.3 : (!mpv.buffering && gap > 1.2)) {
            mpv.seek(s.position)
            if (s.action === "seek") osd.show(said(s, "перемотка на " + Theme.formatTime(s.position), "Перемотка в кімнаті"), 1600)
            else if (!s.paused) osd.show("Синхронізовано з кімнатою")
        }
    }

    function toggleMini() {
        if (!mini && fullscreen) toggleFullscreen()
        miniRequested(!mini)
        forceActiveFocus()
    }
    function close() {
        savePosition()
        mpv.stop()
        if (mini) miniRequested(false)
        if (fullscreen) toggleFullscreen()
        page.closed()
    }
    function toggleFullscreen() {
        const w = page.Window.window
        if (!w || mini) return
        if (fullscreen) {
            w.visibility = restoreVisibility === Window.FullScreen ? Window.Windowed : restoreVisibility
            fullscreen = false
        } else {
            restoreVisibility = w.visibility
            w.visibility = Window.FullScreen
            fullscreen = true
        }
        osd.show(fullscreen ? "Повний екран" : "Віконний режим")
    }
    // Bars stay up while the mouse rests on them, but only if the mouse brought
    // them up: keys show them under a cursor that just happens to lie there.
    property bool pokedByMouse: false
    readonly property bool barHovered: bottomHover.hovered || topHover.hovered
    onBarHoveredChanged: if (!barHovered) hideTimer.restart()
    function poke(byMouse) {
        pokedByMouse = byMouse === true
        controlsVisible = true
        hideTimer.restart()
    }
    function seekBy(sec, message) {
        mpv.seekRelative(sec)
        share("seek")
        poke()
        osd.show(message || ((sec > 0 ? "+" : "") + sec + " с"))
    }

    // Opening / ending / advert under the playhead, if the source marked one
    readonly property var segment: {
        if (playingIndex !== session.index || mpv.duration <= 0) return null
        for (const s of session.segments)
            if (mpv.position >= s.start && mpv.position < s.end - 1) return s
        return null
    }
    property var autoSkipped: ({})   // kinds already jumped over: rewinding into one means wanting to see it
    onSegmentChanged: {
        if (!segment || !Settings.autoSkip || autoSkipped[segment.kind]) return
        if (WatchParty.active && WatchParty.others > 0) return // it would skip for the whole room
        autoSkipped[segment.kind] = true
        Qt.callLater(skipSegment)
    }
    // An ending with next to nothing after it leads straight to the next episode
    readonly property bool segmentIsLast: segment !== null && segment.kind === "ending"
                                          && session.hasNext && mpv.duration - segment.end < 15
    function skipSegment() {
        const s = segment
        if (!s) return
        const last = segmentIsLast
        mpv.seek(s.end)
        poke()
        if (last) { session.next(); osd.show("Наступна серія"); return }
        share("seek")
        osd.show(s.kind === "ad" ? "Рекламу пропущено" : s.kind === "ending" ? "Ендінг пропущено" : "Опенінг пропущено")
    }
    // S and the button in the bar: the marked part if one plays, else a usual opening's length
    function skipOpening() {
        if (segment) skipSegment()
        else seekBy(85, "+85 с")
    }

    readonly property var speeds: [0.5, 0.75, 1, 1.25, 1.5, 1.75, 2]
    function speedLabel(v) { return String(v).replace(".", ",") + "×" }
    function setSpeed(v) {
        mpv.speed = v
        osd.show("Швидкість " + speedLabel(v))
        share("speed")
    }
    function stepSpeed(dir) {
        const i = speeds.indexOf(mpv.speed)
        const n = Math.max(0, Math.min(speeds.length - 1, (i < 0 ? speeds.indexOf(1) : i) + dir))
        setSpeed(speeds[n])
    }

    // Set while the same episode reloads in another quality
    property var switching: null
    function setQuality(label) {
        savePosition()
        switching = { paused: mpv.paused }
        session.setQuality(label, mpv.position)
        switching = null
    }

    function changeVolume(delta) {
        mpv.muted = false
        mpv.volume = Math.max(0, Math.min(100, mpv.volume + delta))
        Settings.volume = mpv.volume
        osd.show("Гучність " + Math.round(mpv.volume) + "%")
    }
    function setUpscaler(id) {
        Settings.upscaler = id
        mpv.upscaler = id
        const ok = mpv.applyUpscaler()
        osd.show(ok ? "Апскейл: " + Settings.upscalerName(id) : "Шейдери апскейлу не знайдено")
    }
    function cycleUpscaler() {
        const list = Settings.upscalerProfiles
        let i = list.findIndex(p => p.id === mpv.upscaler)
        setUpscaler(list[(i + 1) % list.length].id)
    }

    Component.onCompleted: {
        mpv.volume = Settings.volume
        mpv.upscaler = Settings.upscaler
        mpv.applyUpscaler()
        session.start(session.index)
        hideTimer.restart()
        forceActiveFocus()
    }

    Connections {
        target: page.session
        function onStreamReady(url, headers, start) {
            page.playingIndex = page.session.index
            page.finished = false
            if (page.switching) {
                const paused = page.switching.paused
                mpv.load(url, headers, start)
                if (paused) mpv.paused = true
                osd.show("Якість " + page.session.quality)
                return
            }
            page.autoSkipped = {}
            page.held = false
            const r = page.remote
            if (r && r.index === page.session.index) {
                // Joining the room where it is, not where this copy stopped last time
                mpv.load(url, headers, page.remotePosition())
                if (r.paused) mpv.paused = true
                if (r.speed) mpv.speed = r.speed
                page.remote = null
                return
            }
            mpv.load(url, headers, start)
            if (start > 1) osd.show("Продовжуємо з " + Theme.formatTime(start), 2500)
            page.share("episode", start)
        }
        // Still the previous episode's video at this point: keep its position
        function onIndexChanged() { page.savePosition() }
    }

    Connections {
        target: mpv
        // The room's state came while the episode was opening
        function onDurationChanged() {
            if (page.remote && page.remote.index === page.playingIndex && mpv.duration > 0) {
                const r = page.remote
                page.applyRemote({ index: r.index, paused: r.paused, speed: r.speed, by: r.by, action: "", position: page.remotePosition() })
            }
        }
    }
    Connections {
        target: WatchParty
        function onStateRequested() { if (WatchParty.synced && mpv.hasMedia) page.share() }
        function onWaitingForChanged() { page.checkWait() }
        function onWaitOver(position) {
            if (page.held && Math.abs(mpv.position - position) > 0.7) mpv.seek(position)
        }
        function onActiveChanged() { if (!WatchParty.active) { stall.waiting = false; page.release() }
                                     if (WatchParty.active && WatchParty.synced && mpv.hasMedia) page.share() }
    }
    // Lets latecomers and drifted copies catch up
    Timer {
        interval: 15000
        repeat: true
        running: WatchParty.active && WatchParty.synced && mpv.hasMedia && !mpv.paused
        onTriggered: page.share()
    }

    MpvPlayer {
        id: mpv
        anchors.fill: parent
        onEndReached: {
            page.session.reportPosition(page.playingIndex, mpv.duration, mpv.duration)
            if (page.session.hasNext) {
                osd.show("Наступна серія")
                page.session.next()
            } else {
                page.finished = true
            }
        }
        onLoadFailed: {
            osd.show("Пробую ще раз…", 2000)
            page.session.streamFailed(mpv.position)
        }
    }

    // Position autosave for "Продовжити"
    Timer {
        interval: 5000
        repeat: true
        running: mpv.hasMedia && !mpv.paused
        onTriggered: page.savePosition()
    }
    Connections {
        target: mpv
        function onPausedChanged() { if (mpv.paused) page.savePosition() }
    }

    Timer {
        id: hideTimer
        interval: 2600
        onTriggered: page.controlsVisible = page.pokedByMouse && page.barHovered
    }

    // Single click toggles pause, double click toggles fullscreen
    Timer {
        id: clickTimer
        interval: 230
        onTriggered: page.togglePause()
    }
    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: page.showControls ? Qt.ArrowCursor : Qt.BlankCursor
        acceptedButtons: Qt.LeftButton
        enabled: !page.mini
        property point last
        onPositionChanged: e => {
            if (Math.abs(e.x - last.x) + Math.abs(e.y - last.y) > 3) page.poke(true)
            last = Qt.point(e.x, e.y)
        }
        onClicked: clickTimer.restart()
        onDoubleClicked: { clickTimer.stop(); page.toggleFullscreen() }
        onWheel: w => page.changeVolume(w.angleDelta.y > 0 ? 5 : -5)
    }

    MiniControls {
        anchors.fill: parent
        visible: page.mini
        player: mpv
        title: page.session.animeTitle + " · " + page.session.episodeTitle
        skipText: skipButton.text
        canSkip: page.segment !== null
        onTogglePause: page.togglePause()
        onExpand: page.toggleMini()
        onCloseRequested: page.close()
        onSkip: page.skipSegment()
        onSeekRequested: s => { mpv.seek(s); page.share("seek") }
        onVolumeStep: d => page.changeVolume(d)
    }

    // Center: buffering ring, stream errors, OSD
    Spinner {
        anchors.centerIn: parent
        size: 48
        lineWidth: 3.5
        color: "#ffffff"
        running: page.session.resolving || (mpv.buffering && page.session.error === "")
    }
    ColumnLayout {
        anchors.centerIn: parent
        visible: page.session.error !== ""
        spacing: 14
        Icon { Layout.alignment: Qt.AlignHCenter; name: "warning-circle"; size: 40; color: "#ffffff" }
        Text {
            Layout.alignment: Qt.AlignHCenter
            text: page.session.error
            color: "#f2f2f4"
            font.pixelSize: Theme.fontLg
            font.weight: Font.DemiBold
        }
        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 10
            AppButton { text: "Спробувати ще раз"; kind: "primary"; onClicked: page.session.retry() }
            AppButton {
                visible: page.session.hasNext
                text: "Наступна серія"
                onClicked: page.session.next()
            }
        }
    }

    Rectangle {
        id: osd
        anchors.horizontalCenter: parent.horizontalCenter
        y: parent.height * 0.18
        width: osdText.implicitWidth + 32
        height: 40
        radius: 20
        color: Qt.rgba(0.06, 0.06, 0.07, 0.78)
        opacity: 0
        function show(text, ms) {
            osdText.text = text
            osdFade.stop()
            opacity = 1
            osdTimer.interval = ms || 1100
            osdTimer.restart()
        }
        Text {
            id: osdText
            anchors.centerIn: parent
            color: "#f2f2f4"
            textFormat: Text.PlainText
            font.pixelSize: Theme.fontMd
            font.weight: Font.DemiBold
        }
        Timer { id: osdTimer; onTriggered: osdFade.start() }
        NumberAnimation { id: osdFade; target: osd; property: "opacity"; to: 0; duration: 220 }
    }

    // The opening, ending or advert playing now
    AppButton {
        id: skipButton
        anchors.right: parent.right
        anchors.rightMargin: 24
        y: parent.height - height - (page.showControls ? 118 : 36)
        Behavior on y { NumberAnimation { duration: Theme.durMed; easing.type: Easing.OutCubic } }
        visible: !page.mini && page.segment !== null && page.session.error === "" && !page.session.resolving
        implicitHeight: 42
        iconName: "fast-forward"
        foreground: "#141518"
        background: Rectangle {
            radius: Theme.radius
            color: skipButton.hovered ? "#ffffff" : Qt.rgba(1, 1, 1, 0.9)
        }
        text: !page.segment ? "" : page.segment.kind === "ad" ? "Пропустити рекламу"
              : page.segment.kind === "opening" ? "Пропустити опенінг"
              : page.segmentIsLast ? "Наступна серія" : "Пропустити ендінг"
        focusPolicy: Qt.NoFocus
        onClicked: page.skipSegment()
    }

    // Why nothing moves
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        y: parent.height * 0.18 + 50
        visible: page.held || stall.waiting
        width: Math.min(waitText.implicitWidth + 32, page.width - 24)
        height: 40
        radius: 20
        color: Qt.rgba(0.06, 0.06, 0.07, 0.85)
        Text {
            id: waitText
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            textFormat: Text.PlainText
            text: stall.waiting ? "Відео завантажується, кімната чекає" : "Чекаємо, поки завантажиться відео: " + WatchParty.waitingFor
            color: "#f2f2f4"
            font.pixelSize: Theme.fontMd
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }
    }

    PartyChat {
        id: chat
        anchors.fill: parent
        bottomInset: page.showControls && !page.mini ? 128 : 36
        interactive: !page.mini
        onClosed: page.forceActiveFocus()
    }

    // Season finished: offer the next one
    Rectangle {
        id: nextCard
        anchors.centerIn: parent
        visible: !page.mini && page.finished && page.nextSeason.key !== undefined
        width: Math.min(440, page.width - 48)
        height: nextRow.implicitHeight + 32
        radius: Theme.radiusXl
        color: Qt.rgba(0.06, 0.06, 0.07, 0.92)
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, 0.14)
        MouseArea { anchors.fill: parent }   // clicks here don't toggle pause
        RowLayout {
            id: nextRow
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 16
            spacing: 16
            RoundedImage {
                Layout.preferredWidth: 90
                Layout.preferredHeight: 130
                source: Theme.poster(page.nextSeason.poster || "")
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                Text {
                    text: "Сезон завершено. Далі:"
                    color: Qt.rgba(1, 1, 1, 0.7)
                    font.pixelSize: Theme.fontSm
                }
                Text {
                    Layout.fillWidth: true
                    text: page.nextSeason.title || ""
                    color: "#ffffff"
                    font.pixelSize: Theme.fontLg
                    font.weight: Font.Bold
                    wrapMode: Text.Wrap
                    maximumLineCount: 3
                    elide: Text.ElideRight
                }
                RowLayout {
                    Layout.topMargin: 8
                    spacing: 8
                    AppButton {
                        compact: true
                        kind: "primary"
                        iconName: "play-fill"
                        text: "Дивитись"
                        onClicked: { const k = page.nextSeason.key; page.close(); page.openNextSeason(k) }
                    }
                    AppButton {
                        compact: true
                        kind: "ghost"
                        foreground: "#ffffff"
                        text: "Не зараз"
                        onClicked: page.finished = false
                    }
                }
            }
        }
    }

    // Top bar
    Item {
        id: topBar
        anchors.left: parent.left
        anchors.right: parent.right
        height: 120
        opacity: page.showControls && !page.mini ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: Theme.durMed } }
        HoverHandler {
            id: topHover
            property point last
            // Buttons swallow hover moves, so watch the pointer here too
            onPointChanged: {
                const p = point.scenePosition
                if (hovered && Math.abs(p.x - last.x) + Math.abs(p.y - last.y) > 3) page.poke(true)
                last = p
            }
        }

        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.rgba(0, 0, 0, 0.72) }
                GradientStop { position: 1; color: "transparent" }
            }
        }
        RowLayout {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 18
            spacing: 14
            IconButton {
                iconName: "arrow-left"
                iconColor: "#ffffff"
                hoverColor: Qt.rgba(1, 1, 1, 0.12)
                size: 40
                tip: "Назад (Esc)"
                onClicked: page.close()
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    Layout.fillWidth: true
                    text: page.session.animeTitle
                    color: "#ffffff"
                    font.pixelSize: Theme.fontLg
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                }
                Text {
                    Layout.fillWidth: true
                    text: page.session.episodeTitle
                    color: Qt.rgba(1, 1, 1, 0.7)
                    font.pixelSize: Theme.fontSm
                    elide: Text.ElideRight
                }
            }
            AppButton {
                visible: WatchParty.active
                kind: "ghost"
                compact: true
                iconName: "chat-circle"
                foreground: "#ffffff"
                text: page.width > 760 ? "Чат" : ""
                tip: "Написати в кімнату (Enter)"
                onClicked: chat.opened ? chat.close() : chat.open()
            }
            AppButton {
                kind: WatchParty.active ? "primary" : "ghost"
                compact: true
                iconName: "users"
                foreground: WatchParty.active ? Theme.onAccent : "#ffffff"
                text: page.width > 760 ? (WatchParty.active && WatchParty.others > 0 ? "Разом · " + (WatchParty.others + 1) : "Разом") : ""
                tip: "Дивитись разом за посиланням"
                onClicked: partySheet.opened ? partySheet.close() : partySheet.open()
                PartySheet {
                    id: partySheet
                    y: parent.height + 10
                    x: parent.width - width
                    onClosed: page.forceActiveFocus()
                }
            }
            AppButton {
                kind: "ghost"
                compact: true
                iconName: "arrow-square-out"
                foreground: "#ffffff"
                text: page.width > 760 ? "Відкрити в mpv" : ""
                tip: "Продовжити в окремому вікні mpv"
                onClicked: {
                    page.session.openExternal(mpv.position)
                    page.close()
                }
            }
        }
    }

    // Bottom controls
    Item {
        id: bottomBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 150
        opacity: page.showControls && !page.mini ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: Theme.durMed } }
        HoverHandler {
            id: bottomHover
            property point last
            onPointChanged: {
                const p = point.scenePosition
                if (hovered && Math.abs(p.x - last.x) + Math.abs(p.y - last.y) > 3) page.poke(true)
                last = p
            }
        }

        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0; color: "transparent" }
                GradientStop { position: 1; color: Qt.rgba(0, 0, 0, 0.8) }
            }
        }

        ColumnLayout {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: 22
            anchors.rightMargin: 22
            anchors.bottomMargin: 14
            spacing: 6

            RowLayout {
                Layout.fillWidth: true
                spacing: 14
                Text {
                    text: Theme.formatTime(seekBar.dragging ? seekBar.dragValue : mpv.position)
                    color: "#ffffff"
                    font.pixelSize: Theme.fontSm
                    font.weight: Font.DemiBold
                    font.features: { "tnum": 1 }
                }
                SeekBar {
                    id: seekBar
                    Layout.fillWidth: true
                    position: mpv.position
                    duration: mpv.duration
                    buffered: mpv.buffered
                    segments: page.playingIndex === page.session.index ? page.session.segments : []
                    onSeekRequested: s => { mpv.seek(s); page.share("seek"); page.poke(true) }
                }
                Text {
                    text: Theme.formatTime(mpv.duration)
                    color: Qt.rgba(1, 1, 1, 0.7)
                    font.pixelSize: Theme.fontSm
                    font.weight: Font.DemiBold
                    font.features: { "tnum": 1 }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 4

                component PlayerButton: IconButton {
                    iconColor: "#ffffff"
                    hoverColor: Qt.rgba(1, 1, 1, 0.12)
                    size: 40
                    iconSize: 22
                }

                PlayerButton { iconName: "skip-back"; tip: "Попередня серія (P)"; enabled: page.session.hasPrev; onClicked: page.session.prev() }
                PlayerButton { iconName: "arrow-counter-clockwise"; tip: "Назад на 10 с (←)"; onClicked: page.seekBy(-10) }
                PlayerButton {
                    size: 48
                    iconSize: 26
                    iconName: mpv.paused ? "play-fill" : "pause-fill"
                    tip: "Пауза (Пробіл)"
                    onClicked: page.togglePause()
                }
                PlayerButton { iconName: "arrow-clockwise"; tip: "Вперед на 10 с (→)"; onClicked: page.seekBy(10) }
                PlayerButton { iconName: "skip-forward"; tip: "Наступна серія (N)"; enabled: page.session.hasNext; onClicked: page.session.next() }

                AppButton {
                    Layout.leftMargin: 8
                    visible: page.width > 640
                    kind: "ghost"
                    compact: true
                    iconName: "fast-forward"
                    foreground: "#ffffff"
                    text: "+85 с"
                    tip: "Пропустити опенінг (S)"
                    onClicked: page.skipOpening()
                }

                Item { Layout.fillWidth: true }

                PlayerButton {
                    iconName: "list-numbers"
                    tip: "Серії"
                    onClicked: episodeMenu.open()
                    MenuSheet {
                        id: episodeMenu
                        y: -height - 10
                        x: parent.width - width
                        width: 300
                        title: "Серії"
                        value: page.session.index
                        model: page.session.episodes.map((e, i) => ({
                            label: e.title ? e.number + ". " + e.title : "Серія " + e.number, value: i }))
                        onPicked: v => page.session.start(v)
                        onClosed: page.forceActiveFocus()
                    }
                }
                AppButton {
                    kind: "ghost"
                    compact: true
                    foreground: mpv.speed !== 1 ? Theme.accent : "#ffffff"
                    text: page.speedLabel(mpv.speed)
                    tip: "Швидкість ([ та ])"
                    onClicked: speedMenu.open()
                    MenuSheet {
                        id: speedMenu
                        y: -height - 10
                        x: parent.width - width
                        width: 180
                        title: "Швидкість"
                        value: mpv.speed
                        model: page.speeds.map(v => ({ label: v === 1 ? "Звичайна" : page.speedLabel(v), value: v }))
                        onPicked: v => page.setSpeed(v)
                        onClosed: page.forceActiveFocus()
                    }
                }
                AppButton {
                    visible: page.session.quality !== ""
                    kind: "ghost"
                    compact: true
                    foreground: "#ffffff"
                    text: page.session.quality
                    tip: page.session.qualities.length > 1 ? "Якість відео" : "Джерело дає лише цю якість"
                    onClicked: if (page.session.qualities.length > 1) qualityMenu.open()
                    MenuSheet {
                        id: qualityMenu
                        y: -height - 10
                        x: parent.width - width
                        width: 200
                        title: "Якість відео"
                        value: Settings.quality === "" ? "" : page.session.quality
                        model: [{ label: "Найкраща", value: "" }].concat(page.session.qualities.map(q => ({ label: q, value: q })))
                        onPicked: v => page.setQuality(v)
                        onClosed: page.forceActiveFocus()
                    }
                }
                PlayerButton {
                    iconName: "sparkle"
                    tip: "Апскейл: " + Settings.upscalerName(mpv.upscaler) + " (Ctrl+U)"
                    iconColor: mpv.upscaler !== "off" ? Theme.accent : "#ffffff"
                    onClicked: upscaleMenu.open()
                    MenuSheet {
                        id: upscaleMenu
                        y: -height - 10
                        x: parent.width - width
                        title: Settings.shadersAvailable ? "Апскейл у реальному часі" : "Шейдери апскейлу не знайдено"
                        value: mpv.upscaler
                        model: Settings.upscalerProfiles.map(p => ({ label: p.name, value: p.id }))
                        onPicked: v => page.setUpscaler(v)
                        onClosed: page.forceActiveFocus()
                    }
                }
                PlayerButton {
                    iconName: mpv.muted || mpv.volume <= 0 ? "speaker-x" : (mpv.volume < 40 ? "speaker-low" : "speaker-high")
                    tip: "Звук (M)"
                    onClicked: mpv.muted = !mpv.muted
                }
                VolumeSlider {
                    visible: page.width > 640
                    Layout.preferredWidth: 90
                    Layout.rightMargin: 6
                    value: mpv.muted ? 0 : mpv.volume
                    onMoved: v => { mpv.muted = false; mpv.volume = v }
                    onReleased: Settings.volume = mpv.volume
                }
                PlayerButton {
                    iconName: "picture-in-picture"
                    tip: "Міні-плеєр поверх вікон (I)"
                    onClicked: page.toggleMini()
                }
                PlayerButton {
                    iconName: page.fullscreen ? "corners-in" : "corners-out"
                    tip: "Повний екран (F)"
                    onClicked: page.toggleFullscreen()
                }
            }
        }
    }

    // Keys match by physical letter in Latin, Ukrainian and Russian layouts
    function isKey(event, latin, cyr) {
        return event.key === latin || cyr.indexOf(event.key) >= 0
    }
    Keys.onPressed: event => {
        const ctrl = event.modifiers & Qt.ControlModifier
        if (ctrl && isKey(event, Qt.Key_U, [0x413])) { cycleUpscaler(); event.accepted = true; return }
        if (ctrl) return
        event.accepted = true
        if (event.key === Qt.Key_Space || event.key === Qt.Key_K) togglePause()
        else if (event.key === Qt.Key_Left) seekBy(-10)
        else if (event.key === Qt.Key_Right) seekBy(10)
        else if (event.key === Qt.Key_Up) changeVolume(5)
        else if (event.key === Qt.Key_Down) changeVolume(-5)
        else if (isKey(event, Qt.Key_M, [0x42C])) { mpv.muted = !mpv.muted; osd.show(mpv.muted ? "Звук вимкнено" : "Звук увімкнено") }
        else if (isKey(event, Qt.Key_S, [0x406, 0x42B])) skipOpening()
        else if (isKey(event, Qt.Key_BracketLeft, [0x425])) stepSpeed(-1)
        else if (isKey(event, Qt.Key_BracketRight, [0x407, 0x42A])) stepSpeed(1)
        else if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && WatchParty.active) chat.open()
        else if (isKey(event, Qt.Key_N, [0x422])) session.next()
        else if (isKey(event, Qt.Key_P, [0x417])) session.prev()
        else if (isKey(event, Qt.Key_F, [0x410]) || event.key === Qt.Key_F11) toggleFullscreen()
        else if (event.key === Qt.Key_Escape) { if (mini) toggleMini(); else if (fullscreen) toggleFullscreen(); else close() }
        else if (isKey(event, Qt.Key_I, [0x428])) toggleMini()
        else event.accepted = false
        if (event.accepted) poke()
    }
}
