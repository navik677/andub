import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Andub

ApplicationWindow {
    id: window
    width: 1320
    height: 860
    minimumWidth: mini ? 280 : 720
    minimumHeight: mini ? 158 : 520
    visible: true
    title: player.active ? player.title + " - Andub" : "Andub"
    color: Theme.bg

    property string section: Catalog.favoritesMode ? "favorites" : "catalog"

    // ---- Mini-player: this same window, small, frameless and above the others
    property bool mini: false
    property rect fullGeometry
    property int fullVisibility: Window.Windowed
    // The pages keep the size they had, so their layout and scroll don't move
    property size fullSize: Qt.size(width, height)
    property rect miniGeometry   // where the viewer left it last time
    function setMini(on) {
        if (on === mini) return
        if (on) {
            fullSize = Qt.size(contentItem.width, contentItem.height)
            fullVisibility = visibility
            if (visibility !== Window.Windowed) visibility = Window.Windowed
            fullGeometry = Qt.rect(x, y, width, height)
            mini = true
            flags = Qt.Window | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
            const s = screen
            const g = miniGeometry.width > 0 ? miniGeometry
                : Qt.rect(s.virtualX + s.width - 480 - 24, s.virtualY + s.height - 270 - 72, 480, 270)
            setGeometry(g.x, g.y, g.width, g.height)
        } else {
            miniGeometry = Qt.rect(x, y, width, height)
            flags = Qt.Window
            mini = false
            // Once the title bar is back: before that its size is not counted in
            Qt.callLater(() => {
                setGeometry(fullGeometry.x, fullGeometry.y, fullGeometry.width, fullGeometry.height)
                if (fullVisibility === Window.Maximized) visibility = Window.Maximized
                requestActivate()
            })
        }
    }

    // ---- Browser-style history --------------------------------------------
    // Each entry: { section, details (Details object or null), catalog (Catalog.saveState()) }.
    // A new move drops the forward entries; Back/Forward re-apply an entry.
    property var history: []
    property int historyIndex: -1
    property bool restoringHistory: false
    readonly property bool canGoBack: historyIndex > 0 && !player.active
    readonly property bool canGoForward: historyIndex >= 0 && historyIndex < history.length - 1 && !player.active

    function currentEntry() {
        return {
            section: section,
            details: pages.currentIndex === 0 && browse.depth > 1 && browse.currentItem ? browse.currentItem.details : null,
            catalog: Catalog.saveState()
        }
    }
    function recordHistory() {
        if (restoringHistory) return
        const e = currentEntry()
        const h = history.slice(0, historyIndex + 1)
        const last = h.length ? h[h.length - 1] : null
        if (last && last.section === e.section && last.details === e.details) {
            last.catalog = e.catalog       // same place: just refresh its catalog state
        } else {
            h.push(e)
            if (h.length > 100) h.shift()  // keep it bounded
        }
        history = h
        historyIndex = h.length - 1
    }
    function goHistory(delta) {
        const target = historyIndex + delta
        if (player.active || target < 0 || target >= history.length) return
        // Leaving this place: remember what the catalog showed here
        if (historyIndex >= 0) history[historyIndex].catalog = Catalog.saveState()
        restoringHistory = true
        applyEntry(history[target])
        historyIndex = target
        restoringHistory = false
    }
    function goBack() { goHistory(-1) }
    function goForward() { goHistory(1) }
    function applyEntry(e) {
        if (e.section === "catalog" || e.section === "favorites") {
            Catalog.restoreState(e.catalog)
            pages.currentIndex = 0
            const shown = browse.depth > 1 && browse.currentItem ? browse.currentItem.details : null
            if (shown !== e.details) {
                browse.pop(null)
                if (e.details) browse.push(detailsComponent, { details: e.details })
            }
        } else {
            pages.currentIndex = e.section === "downloads" ? 1 : 2
        }
        section = e.section
    }

    function navigate(target) {
        if (target === "catalog") {
            // Always the front page: no search, filters or sorting left over
            browse.pop(null)
            catalogPage.goHome()
            pages.currentIndex = 0
            section = target
        } else if (target === "favorites") {
            browse.pop(null)
            Catalog.favoritesMode = true
            pages.currentIndex = 0
            section = target
        } else {
            pages.currentIndex = target === "downloads" ? 1 : 2
            section = target
        }
        recordHistory()
    }

    function openDetails(row) {
        // Keep the catalog state of the page we're leaving
        if (historyIndex >= 0) history[historyIndex].catalog = Catalog.saveState()
        const d = Catalog.openDetails(row)
        if (d) {
            browse.push(detailsComponent, { details: d })
            recordHistory()
        }
    }

    // A title from the "Продовжити перегляд" rows; play = resume right away
    function openRecent(key, play) {
        if (historyIndex >= 0) history[historyIndex].catalog = Catalog.saveState()
        const d = Recent.openDetails(key)
        if (d) {
            browse.push(detailsComponent, { details: d, autoPlay: play })
            recordHistory()
        }
    }

    // Watching together: open whatever the room plays
    property var partyDetails: null   // title page being loaded for the room
    property var partyPending: null   // the room's latest state
    property double partyPendingAt: 0
    Connections {
        target: WatchParty
        // In the player the chat is over the video
        function onChatReceived(name, text, own) { if (!player.active && !own) Notifier.toast(name + ": " + text, false) }
        function onLinkOpened() {
            window.setMini(false)
            window.show()
            window.raise()
            window.requestActivate()
        }
        function onRemoteState(s) {
            if (player.active && player.session && player.session.key === s.key && player.item) {
                player.item.applyRemote(s)
                return
            }
            window.partyPending = s
            window.partyPendingAt = Date.now()
            if (window.partyDetails && window.partyDetails.key === s.key) return // still loading it
            const d = WatchParty.openRemote()
            if (!d) return
            window.partyDetails = d
            if (!d.loading) window.playParty()
        }
    }
    Connections {
        target: window.partyDetails
        function onLoadingChanged() { if (!window.partyDetails.loading) window.playParty() }
    }
    function playParty() {
        const d = partyDetails, s = partyPending
        partyDetails = null
        if (!d || !s) return
        if (d.episodes.count === 0) {
            Notifier.toast("Не вдалося відкрити серії тайтлу, який дивляться в кімнаті", true)
            return
        }
        if (player.active && player.item) player.item.close()
        if (historyIndex >= 0) history[historyIndex].catalog = Catalog.saveState()
        browse.push(detailsComponent, { details: d }) // where closing the player lands
        recordHistory()
        const session = d.createSession(Math.min(s.index, d.episodes.count - 1))
        if (session) player.open(session)
    }

    Connections {
        target: Library
        // The new-episodes notification was clicked
        function onOpened() {
            window.show()
            window.raise()
            window.requestActivate()
            if (player.active) return
            Catalog.savedList = ""
            window.navigate("favorites")
        }
    }

    RowLayout {
        width: window.mini ? window.fullSize.width : parent.width
        height: window.mini ? window.fullSize.height : parent.height
        visible: !window.mini
        spacing: 0

        NavRail {
            Layout.fillHeight: true
            current: window.section
            downloadsActive: Downloads.activeCount
            canGoBack: window.canGoBack
            canGoForward: window.canGoForward
            onNavigate: s => window.navigate(s)
            onBack: window.goBack()
            onForward: window.goForward()
        }

        StackLayout {
            id: pages
            Layout.fillWidth: true
            Layout.fillHeight: true

            StackView {
                id: browse
                initialItem: CatalogPage {
                    id: catalogPage
                    focus: true
                    onOpenAnime: row => window.openDetails(row)
                    onOpenRecent: (key, play) => window.openRecent(key, play)
                }
                onCurrentItemChanged: if (currentItem) currentItem.forceActiveFocus()

                pushEnter: Transition {
                    ParallelAnimation {
                        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 260; easing.type: Easing.OutCubic }
                        NumberAnimation { property: "x"; from: 32; to: 0; duration: 320; easing.type: Easing.OutCubic }
                    }
                }
                pushExit: Transition {
                    NumberAnimation { property: "opacity"; from: 1; to: 0; duration: 180 }
                }
                popEnter: Transition {
                    NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 240; easing.type: Easing.OutCubic }
                }
                popExit: Transition {
                    ParallelAnimation {
                        NumberAnimation { property: "opacity"; from: 1; to: 0; duration: 200 }
                        NumberAnimation { property: "x"; from: 0; to: 32; duration: 220; easing.type: Easing.InCubic }
                    }
                }
            }

            DownloadsPage {}
            SettingsPage {}
        }
    }

    Component {
        id: detailsComponent
        DetailsPage {
            onBack: {
                const prev = window.historyIndex > 0 ? window.history[window.historyIndex - 1] : null
                if (prev && prev.details === null && (prev.section === "catalog" || prev.section === "favorites")) {
                    window.goBack()
                } else {
                    browse.pop()
                    window.recordHistory()
                }
            }
            onOpenNextSeason: key => window.openRecent(key, false)
            onOpenOther: other => {
                browse.push(detailsComponent, { details: other })
                window.recordHistory()
            }
            onPlay: index => {
                const s = details.createSession(index)
                if (s) player.open(s)
            }
        }
    }

    // The player covers the whole window, including the navigation rail
    Loader {
        id: player
        anchors.fill: parent
        active: false
        z: 10
        property var session: null
        property string title: session ? session.animeTitle : ""
        function open(s) {
            session = s
            active = true
        }
        sourceComponent: PlayerPage {
            session: player.session
            mini: window.mini
            onMiniRequested: on => window.setMini(on)
            onOpenNextSeason: key => Qt.callLater(() => window.openRecent(key, true))
            onClosed: {
                player.active = false
                player.session = null
                const top = browse.currentItem as Item
                if (top) top.forceActiveFocus()
            }
        }
        onLoaded: {
            // Opened for the room: start where the room is
            if (window.partyPending && window.partyPending.key === session.key) {
                item.remote = window.partyPending
                item.remoteAt = window.partyPendingAt
                window.partyPending = null
            }
            if (devAction !== "") item.mpvPlayer.muted = true // test runs stay silent
            item.forceActiveFocus()
        }
    }

    UpdateBanner {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 22
        z: 5   // under the player, which covers the window
    }

    PartyPill {
        visible: WatchParty.active && !player.active
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.leftMargin: pages.x + 22
        anchors.bottomMargin: 22
        z: 5
    }

    ToastHost {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 28
        z: 20
    }

    Shortcut {
        sequences: [StandardKey.Find, "Ctrl+K"]
        enabled: !player.active && pages.currentIndex === 0 && browse.depth === 1
        onActivated: catalogPage.focusSearch()
    }

    // Alt+Left/Right like a browser; Backspace when no text field takes it
    Shortcut {
        sequences: ["Alt+Left", StandardKey.Back, "Backspace"]
        enabled: window.canGoBack
        onActivated: window.goBack()
    }
    Shortcut {
        sequences: ["Alt+Right", StandardKey.Forward]
        enabled: window.canGoForward
        onActivated: window.goForward()
    }
    // Mouse side buttons, anywhere in the window (the player has its own controls)
    TapHandler {
        acceptedButtons: Qt.BackButton | Qt.ForwardButton
        enabled: !player.active
        onTapped: (point, button) => button === Qt.BackButton ? window.goBack() : window.goForward()
    }

    Component.onCompleted: {
        Catalog.refresh()
        recordHistory()
    }

    // Screenshot automation, only loaded when ANDUB_DEV_ACTION is set (see main.cpp)
    Loader {
        active: devAction !== ""
        source: "DevDriver.qml"
    }
}
