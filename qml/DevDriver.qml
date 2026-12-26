import QtQuick

// Drives the UI into a given state for screenshots during development.
// ANDUB_DEV_ACTION: settings[:end] | downloads | favorites | details:<row> | play:<row> | testfile:<path> | reopen:<path>
//                   filters[:<provider index>] (opens the filter panel) | filtered[:<provider index>] (sample filter applied)
//                   gohome[:<provider index>] (filter + search + details page, then "Каталог" in the rail)
//                   resume (details of row 0, logs the resume state, presses the main button, logs the player position)
//                   rewatch (plays row 0 to 95%, logs "watched", then resets the title's progress and logs again)
//                   history (filter -> details -> settings, then back x2, forward x2; logs each step)
//                   hide (plays row 0, seeks with seekBy, logs whether the controls hide)
//                   recent (plays row 0, seeks, closes, logs the front page rows, continues from the row)
//                   update (checks GitHub, logs the updater state)
//                   scroll (scrolls the catalog down in steps, logs the position)
//                   season (plays the last episode of the first search hit for the title below to its end, logs the suggestion)
//                   clear (searches, then empties the search field; logs both)
//                   party-sheet (plays row 0, creates a room, opens its sheet)  party-pill (joins an empty room, stays in the catalog)
//                   party-log (only logs the room state; for andub:// link tests)
//                   party-host (creates a room, plays row 0, then pauses, seeks and switches episodes as the user would)
//                   party-join:<code> (joins the room and logs what this copy plays)
//                   count (logs how many titles the catalog holds after 15 s)
Item {
    readonly property var parts: devAction.split(":")
    readonly property string what: parts[0]
    readonly property string arg: parts.slice(1).join(":")

    Timer {
        interval: 2500
        running: true
        onTriggered: {
            if (scenarios[what]) { scenarios[what](); return }
            if (what === "hide") {
                window.openDetails(0)
                hideStep.start()
                return
            }
            if (what === "recent") {
                window.openDetails(0)
                recentStep.start()
                return
            }
            if (what === "update") {
                Updater.check()
                updateLog.start()
                return
            }
            if (what === "scroll") {
                scrollStep.start()
                return
            }
            if (what === "season") {
                Catalog.query = "Операция: Семейка Ёдзакура"
                seasonStep.start()
                return
            }
            if (what === "clear") {
                Catalog.query = "токийс"
                clearStep.start()
                return
            }
            if (what === "party-sheet") {
                window.openDetails(0)
                partySheet.start()
                return
            }
            if (what === "party-pill") {
                WatchParty.join("andub://watch/AAAAAAAAAAAAAAAAAAAAAA")
                if (arg === "settings") window.navigate("settings")
                return
            }
            if (what === "party-log") {
                partyLog.start()
                return
            }
            if (what === "party-host") {
                partyLog.start()
                window.openDetails(0)
                partyHost.start()
                return
            }
            if (what === "party-join") {
                WatchParty.join(arg)
                partyLog.start()
                return
            }
            if (what === "count") {
                countLog.start()
                return
            }
            if (what === "history") {
                historyStep.start()
                return
            }
            if (what === "rewatch") {
                window.openDetails(0)
                rewatchStep.start()
                return
            }
            if (what === "resume") {
                window.openDetails(0)
                resumeStep.start()
                return
            }
            if (what === "gohome") {
                if (arg !== "") Catalog.providerIndex = parseInt(arg)
                Catalog.sort = 2
                Catalog.kinds = [1]
                Catalog.query = "а"
                home.start()
                return
            }
            if (what === "filters" || what === "filtered") {
                if (arg !== "") Catalog.providerIndex = parseInt(arg)
                if (what === "filters") { catalogPage.openFilters(); Catalog.selectedGenres = ["Комедия"] }
                else {
                    Catalog.sort = 2
                    Catalog.selectedGenres = ["Комедия"]
                    Catalog.kinds = [1]
                    Catalog.yearFrom = 2015
                }
                return
            }
            if (what === "settings" || what === "downloads" || what === "favorites") {
                window.navigate(what)
                if (arg === "end") {
                    const page = pages.children[pages.currentIndex]
                    page.contentY = Math.max(0, page.contentHeight - page.height)
                }
                return
            }
            window.openDetails(what === "testfile" || what === "reopen" ? 0 : parseInt(arg || "0"))
            if (what !== "details") play.start()
        }
    }
    // Newer scenarios: a list of [ms to wait, function], run in order
    function run(steps) { runner.steps = steps; runner.next() }
    Timer {
        id: runner
        property var steps: []
        function next() {
            if (steps.length === 0) return
            interval = steps[0][0]
            start()
        }
        onTriggered: {
            const f = steps[0][1]
            steps = steps.slice(1)
            f()
            next()
        }
    }
    function playerLog(tag) {
        const p = player.item, m = p ? p.mpvPlayer : null
        console.log("[" + what + "] " + tag + (m ? ": ep=" + p.session.index + " pos=" + m.position.toFixed(1) + "/" + Math.round(m.duration)
            + " paused=" + m.paused + " speed=" + m.speed + " quality=" + p.session.quality + "/" + p.session.qualities
            + " segment=" + (p.segment ? p.segment.kind : "-") : ": no player"))
    }
    readonly property var scenarios: ({
        // idle: does nothing (the window is driven from outside)
        "idle": () => {},
        // airing:<query>: the first hit's page, logs its countdown
        "airing": () => {
            Catalog.query = arg
            const log = () => console.log("[airing] " + browse.currentItem.details.key + " rev=" + Schedule.revision + " " + JSON.stringify(Schedule.next(browse.currentItem.details.key)))
            run([[4000, () => window.openDetails(0)], [100, log], [4000, log], [4000, log]])
        },
        // seeks:<file>: jumps around a local file every half a second, to look for torn frames
        "seeks": () => {
            window.openDetails(0)
            const jump = () => { player.item.mpvPlayer.seek(2 + Math.random() * 60); run([[450, jump]]) }
            run([[4000, () => browse.currentItem.play(0)], [4000, () => player.item.mpvPlayer.load("file:///" + arg, {})], [2000, jump]])
        },
        // skip:<row>: opening and ending of the second episode, by hand and automatically; speed; quality
        "skip": () => {
            window.openDetails(parseInt(arg || "1"))
            const seg = k => player.item.session.segments.find(s => s.kind === k)
            run([[5000, () => browse.currentItem.play(1)],
                 [9000, () => { console.log("[skip] " + JSON.stringify(player.item.session.segments)); player.item.mpvPlayer.seek(seg("opening").start + 5) }],
                 [4000, () => { playerLog("in opening"); player.item.skipSegment() }],
                 [4000, () => { playerLog("after button"); player.item.setSpeed(2) }],
                 [4000, () => { playerLog("4 s at 2x"); player.item.setSpeed(1); player.item.setQuality("480p") }],
                 [7000, () => { playerLog("480p"); player.item.setQuality(""); }],
                 [7000, () => { playerLog("best"); Settings.autoSkip = true; player.item.mpvPlayer.seek(seg("opening").start - 3) }],
                 [9000, () => { playerLog("auto opening"); player.item.mpvPlayer.seek(seg("ending").start - 3) }],
                 [9000, () => { playerLog("auto ending"); Settings.autoSkip = false }],
                 [6000, () => playerLog("end")]])
        },
        // mini[:back]: into the mini-player (and back); logs the window
        "mini": () => {
            const log = t => { playerLog(t); console.log("[mini] window " + [window.x, window.y, window.width, window.height]
                + " flags=" + (window.flags & Qt.WindowStaysOnTopHint ? "top" : "normal") + " visibility=" + window.visibility + " grid=" + catalogPage.gridView.width) }
            window.openDetails(2)
            run([[4000, () => browse.currentItem.play(1)],
                 [4000, () => { log("before"); player.item.toggleMini() }],
                 [2500, () => { log("mini"); player.item.mpvPlayer.paused = true
                                if (arg === "back") { player.item.toggleMini() } }],
                 [2500, () => log(arg === "back" ? "restored" : "still mini")]])
        },
        // lists: puts three titles into lists, shows the page (with a shortened episode count for a badge)
        "lists": () => {
            run([[1500, () => window.openDetails(0)], [3500, () => { browse.currentItem.details.savedList = "watching"; window.goBack() }],
                 [800, () => window.openDetails(1)], [3500, () => { browse.currentItem.details.savedList = "planned"; window.goBack() }],
                 [800, () => window.openDetails(2)], [3500, () => { browse.currentItem.details.savedList = "favorite"; window.navigate("favorites") }],
                 [1200, () => { console.log("[lists] " + JSON.stringify(Library.lists) + " shown=" + Catalog.results.count); Catalog.savedList = "watching" }],
                 [800, () => { console.log("[lists] watching shown=" + Catalog.results.count); Catalog.savedList = "" }]])
        },
        // room-host / room-join:<code>: names, chat, reactions, waiting for a stalled copy
        "room-host": () => {
            Settings.partyName = "Оля"
            roomLog.start()
            window.openDetails(0)
            run([[3500, () => browse.currentItem.play(0)], [3000, () => { WatchParty.createRoom(); console.log("[room] code " + WatchParty.code) }],
                 [16000, () => { WatchParty.say("Привіт! <b>дивимось</b>"); WatchParty.react("🔥") }],
                 [6000, () => player.item.togglePause()], [3000, () => player.item.togglePause()],
                 [12000, () => player.item.seekBy(60)], [6000, () => { player.item.partyChat.open(); player.item.poke() }]])
        },
        // seed: a few started and listed titles, for screenshots (run again with the same data folder)
        "seed": () => {
            const lists = ["watching", "watching", "favorite", "planned", "favorite", "watching", "planned", "favorite"]
            let steps = []
            for (let i = 0; i < lists.length; ++i) {
                steps.push([i ? 500 : 1500, () => window.openDetails(i)])
                steps.push([3000, () => { const d = browse.currentItem.details
                    d.savedList = lists[i]
                    if (i < 6) { const s = d.createSession(0); s.reportPosition(0, 1390, 1400); s.reportPosition(1, 250 + i * 170, 1400) }
                    window.goBack() }])
            }
            run(steps)
        },
        // room-shot / room-friend:<code>: the chat for a screenshot
        "room-shot": () => {
            Settings.partyName = "Оля"
            Catalog.query = "Фрирен"
            roomLog.start()
            run([[3500, () => window.openDetails(0)], [3500, () => browse.currentItem.play(1)],
                 [3500, () => { WatchParty.createRoom(); console.log("[room] code " + WatchParty.code) }],
                 [2000, () => { player.item.mpvPlayer.seek(parseInt(arg || "420")); player.item.share("seek") }],
                 [16500, () => WatchParty.say("О, моя улюблена серія!")],
                 [6500, () => { WatchParty.react("🔥"); player.item.partyChat.open(); player.item.poke() }]])
        },
        "room-friend": () => {
            Settings.partyName = "Макс"
            WatchParty.join(arg)
            run([[16500, () => WatchParty.say("Чай готовий, дивимось 🍵")], [4500, () => WatchParty.react("😍")]])
        },
        // The room goes to the next episode while both watch
        "room-next": () => {
            Settings.partyName = "Оля"
            roomLog.start()
            window.openDetails(0)
            run([[3500, () => browse.currentItem.play(0)], [3000, () => { WatchParty.createRoom(); console.log("[room] code " + WatchParty.code) }],
                 [15000, () => { console.log("[room] next"); player.item.session.next() }]])
        },
        "room-follow": () => { Settings.partyName = "Макс"; roomLog.start(); WatchParty.join(arg) },
        "room-join": () => {
            Settings.partyName = "Макс"
            roomLog.start()
            WatchParty.join(arg)
            run([[13000, () => { WatchParty.say("О, вже бачу"); WatchParty.react("😂") }],
                 [12000, () => { console.log("[room] stall on"); player.item.debugStall = true }], [6000, () => { console.log("[room] stall off"); player.item.debugStall = false }]])
        },
        // everywhere:<query>: the search over all sources, logs how the results come in
        "everywhere": () => {
            Catalog.providerIndex = -1
            const log = t => { const by = {}
                for (let i = 0; i < Catalog.results.count; ++i) { const n = Catalog.results.data(Catalog.results.index(i, 0), 266); by[n] = (by[n] || 0) + 1 }
                console.log("[everywhere] " + t + ": " + Catalog.results.count + " " + JSON.stringify(by) + " loading=" + Catalog.loading + "/" + Catalog.loadingMore) }
            run([[500, () => { log("empty"); Catalog.query = arg }], [1500, () => log("1.5 s")], [3000, () => log("4.5 s")], [8000, () => log("12.5 s")]])
        },
        // dub:<query>: opens the first hit, marks progress, finds it elsewhere and opens the first one there
        "dub": () => {
            Catalog.query = arg
            const log = t => { const d = browse.currentItem.details
                console.log("[dub] " + t + ": " + d.providerName + " / " + d.title + " watched=" + d.watchedCount + " resume=" + d.resumeNumber + "@" + d.resumePosition + " eps=" + d.episodes.count) }
            run([[4000, () => window.openDetails(0)],
                 [4000, () => { const s = browse.currentItem.details.createSession(0); s.reportPosition(0, 1390, 1400); s.reportPosition(1, 300, 1400)
                                log("here"); browse.currentItem.details.findElsewhere() }],
                 [12000, () => { console.log("[dub] elsewhere " + JSON.stringify(browse.currentItem.details.elsewhere) + " searching=" + browse.currentItem.details.searchingElsewhere)
                                 const o = browse.currentItem.details.openElsewhere(0); if (o) browse.currentItem.openOther(o) }],
                 [6000, () => log("there")]])
        },
        // news: checks the listed titles at once (run after "lists" with a lowered "seen"/"latest" in favorites.json)
        "news": () => {
            window.navigate("favorites")
            if (arg === "away") window.showMinimized()
            run([[100, () => Library.checkNow()], [8000, () => console.log("[news] fresh titles=" + Library.freshTitles)],
                 [100, () => { if (arg === "away") window.showNormal() }]])
        },
        "skipshot": () => {
            window.openDetails(parseInt(arg || "1"))
            run([[5000, () => browse.currentItem.play(1)],
                 [8000, () => player.item.mpvPlayer.seek(player.item.session.segments[0].start + 5)],
                 [3000, () => { player.item.mpvPlayer.paused = true; player.item.poke() }]])
        },
    })

    Timer {
        id: roomLog
        interval: 1000
        repeat: true
        onTriggered: {
            const p = player.item, m = p ? p.mpvPlayer : null
            console.log("[room] t=" + (Date.now() / 1000 % 1000).toFixed(1) + " with=" + WatchParty.names + " waitingFor=" + WatchParty.waitingFor
                + (m ? " pos=" + m.position.toFixed(1) + " paused=" + m.paused + " held=" + p.held + " buffering=" + m.buffering : " no player"))
        }
    }
    Connections {
        target: WatchParty
        enabled: roomLog.running
        function onChatReceived(name, text, own) { console.log("[room] chat " + name + ": " + text + (own ? " (own)" : "")) }
        function onReactionReceived(name, emoji) { console.log("[room] reaction " + name + " " + emoji) }
        function onRemoteState(s) { console.log("[room] state by=" + s.by + " action=" + s.action + " paused=" + s.paused + " pos=" + s.position.toFixed(1)) }
        function onWaitOver(p) { console.log("[room] wait over at " + p.toFixed(1)) }
    }
    Timer {
        id: play
        interval: 2500
        onTriggered: {
            browse.currentItem.play(0)
            pause.start()
        }
    }
    Timer {
        id: pause
        interval: what === "testfile" || what === "reopen" ? 5000 : 9000
        onTriggered: {
            if (!player.item) return
            const p = player.item.mpvPlayer
            if (what === "testfile" || what === "reopen") {
                p.load("file://" + arg, {})
                freeze.start()
            } else {
                p.seek(400)
                freeze.start()
            }
        }
    }
    Timer {
        id: freeze
        interval: 2500
        onTriggered: {
            if (what === "reopen" && !reopened) {
                reopened = true
                player.item.close()   // tears down MpvPlayer while a file is playing
                play.start()
                return
            }
            player.item.mpvPlayer.paused = true
            player.item.poke()
        }
    }
    property bool reopened: false
    Timer {
        id: seasonStep
        interval: 7000
        property int step: 0
        function log(tag) {
            const d = browse.currentItem.details
            console.log("[season] " + tag + ": page=" + (d ? d.title : "-") + " next=" + (d ? JSON.stringify(browse.currentItem.nextSeason.title) : "-")
                        + " card=" + (player.item ? player.item.finished + "/" + player.item.nextSeason.title : "-")
                        + " row=" + JSON.stringify(Recent.continueWatching.map(m => [m.title, m.next])) + " watched=" + Recent.watched.length)
        }
        onTriggered: {
            switch (step++) {
            case 0: {
                let row = 0
                for (let i = 0; i < Catalog.results.count; ++i) {
                    const t = Catalog.results.data(Catalog.results.index(i, 0), 258)
                    if (t === "Операция: Семейка Ёдзакура") row = i
                }
                window.openDetails(row); interval = 6000; break
            }
            case 1: browse.currentItem.play(browse.currentItem.episodeCount - 1); interval = 9000; break
            case 2: player.item.mpvPlayer.seek(player.item.mpvPlayer.duration - 4); interval = 14000; break
            case 3: log("at the end"); player.item.close(); interval = 1500; break
            case 4: log("title page"); window.openRecent("next:" + browse.currentItem.details.key, false); interval = 6000; break
            case 5: log("opened the next season"); window.navigate("catalog"); interval = 2500; break
            case 6: log("front page"); return
            }
            restart()
        }
    }
    Timer {
        id: scrollStep
        interval: 500
        property int step: 0
        onTriggered: {
            const g = catalogPage.gridView
            if (step % 2 === 0) g.flick(0, -2200)
            console.log("[scroll] " + step + ": y=" + Math.round(g.contentY) + " origin=" + Math.round(g.originY) + " h=" + Math.round(g.contentHeight)
                        + " header=" + (g.headerItem ? Math.round(g.headerItem.height) : "-") + " count=" + Catalog.results.count
                        + " gen=" + Catalog.generation + " more=" + Catalog.loadingMore)
            if (++step < 44) restart()
        }
    }
    Timer {
        id: updateLog
        interval: 8000
        onTriggered: console.log("[update] state=" + Updater.state + " version=" + Updater.version + " error=" + Updater.error
                                 + " installed=" + Updater.installed + " automatic=" + Updater.automatic)
    }
    Timer {
        id: recentStep
        interval: 7000
        property int step: 0
        function log(tag) {
            console.log("[recent] " + tag + ": continue=" + JSON.stringify(Recent.continueWatching.map(m => [m.title, m.episode, Math.round(m.position), m.fraction.toFixed(2)]))
                        + " watched=" + Recent.watched.length + " player=" + (player.item ? Math.round(player.item.mpvPlayer.position) : "-"))
        }
        onTriggered: {
            switch (step++) {
            case 0: log("start"); browse.currentItem.play(0); interval = 8000; break
            case 1: player.item.mpvPlayer.seek(300); interval = 5000; break
            case 2: player.item.close(); window.navigate("catalog"); interval = 3000; break
            case 3: log("after closing at ~300 s"); window.openRecent(Recent.continueWatching[0].key, true); interval = 14000; break
            case 4: log("continued from the row"); player.item.mpvPlayer.seek(player.item.mpvPlayer.duration * 0.95); interval = 8000; break
            case 5: log("after 95 %"); player.item.close(); window.navigate("catalog"); return
            }
            restart()
        }
    }
    Timer {
        id: hideStep
        interval: 7000
        property int step: 0
        function log(tag) {
            const p = player.item
            if (!p) return
            const m = p.mpvPlayer
            console.log("[hide] " + tag + ": pos=" + m.position.toFixed(1) + "/" + Math.round(m.duration) + " buf=" + Math.round(m.buffered)
                        + " paused=" + m.paused + " buffering=" + m.buffering + " ep=" + p.session.index + " err=" + p.session.error
                        + " shown=" + p.showControls + " hovered=" + p.barHovered + " mouse=" + p.pokedByMouse)
        }
        onTriggered: {
            if (step === 0) { browse.currentItem.play(0); interval = 1000 }
            else {
                if (step === 15) { player.item.seekBy(10); player.item.seekBy(10) }
                if (step === 26) player.item.seekBy(-10)
                if (step === 36) player.item.mpvPlayer.seek(player.item.mpvPlayer.duration - 100)
                log(step)
            }
            if (++step < 46) restart()
        }
    }
    Timer {
        id: clearStep
        property int step: 0
        interval: 5000
        repeat: true
        onTriggered: {
            console.log("[clear] text='" + catalogPage.searchField.text + "' query='" + Catalog.query + "' results=" + Catalog.results.count)
            if (++step === 1) catalogPage.searchField.reset()
            else stop()
        }
    }
    // Both copies log the same line every 2 s, so the two logs line up
    Timer {
        id: partyLog
        interval: 2000
        repeat: true
        onTriggered: {
            const p = player.item
            if (p) p.mpvPlayer.muted = true   // two copies on one machine
            console.log("[party] t=" + Math.round(Date.now() / 1000) + " code=" + WatchParty.code + " connected=" + WatchParty.connected
                        + " others=" + WatchParty.others + " synced=" + WatchParty.synced
                        + (p ? " key=" + p.session.key + " ep=" + p.session.index + " pos=" + p.mpvPlayer.position.toFixed(1)
                               + " paused=" + p.mpvPlayer.paused + " buffering=" + p.mpvPlayer.buffering : " player=none"))
        }
    }
    Timer {
        id: partySheet
        property int step: 0
        interval: 2500
        onTriggered: {
            switch (step++) {
            case 0: browse.currentItem.play(0); interval = 6000; break
            case 1: WatchParty.createRoom(); player.item.openParty(); console.log("[party] sheet open=" + player.item.menusOpen); interval = 1500; break
            case 2: console.log("[party] sheet still open=" + player.item.menusOpen); return
            }
            start()
        }
    }
    // Host script, times from the start of playback
    Timer {
        id: partyHost
        property int step: 0
        interval: 2500
        onTriggered: {
            const p = player.item
            switch (step++) {
            case 0: browse.currentItem.play(0); interval = 3000; break
            case 1: WatchParty.createRoom(); console.log("[party] room " + WatchParty.code); interval = 40000; break
            case 2: console.log("[party] host: pause"); p.togglePause(); interval = 8000; break
            case 3: console.log("[party] host: play"); p.togglePause(); interval = 8000; break
            case 4: console.log("[party] host: seek to 300"); p.mpvPlayer.seek(300); p.share("seek"); interval = 15000; break
            case 5: console.log("[party] host: next episode"); p.session.next(); interval = 25000; break
            case 6: console.log("[party] host: done"); return
            }
            start()
        }
    }
    Timer {
        id: countLog
        interval: 12500
        onTriggered: console.log("[count] provider=" + Catalog.providers[Catalog.providerIndex] + " results=" + Catalog.results.count
                                 + " hasMore=" + Catalog.hasMore + " loading=" + Catalog.loading + "/" + Catalog.loadingMore)
    }
    Timer {
        id: historyStep
        interval: 4000
        property int step: 0
        onTriggered: {
            const top = browse.currentItem
            const log = tag => console.log("[history] " + tag + ": section=" + window.section + " page=" + pages.currentIndex
                + " depth=" + browse.depth + " title=" + (browse.depth > 1 && top.details ? top.details.title : "-")
                + " kinds=" + JSON.stringify(Catalog.kinds) + " entries=" + window.history.length + " at=" + window.historyIndex
                + " back=" + window.canGoBack + " fwd=" + window.canGoForward)
            switch (step++) {
            case 0: Catalog.kinds = [1]; log("filter set"); break
            case 1: window.openDetails(0); log("details"); break
            case 2: window.navigate("settings"); log("settings"); break
            case 3: window.goBack(); log("back 1"); break
            case 4: window.goBack(); log("back 2"); break
            case 5: window.goForward(); log("forward 1"); break
            case 6: window.goForward(); log("forward 2"); break
            case 7: window.goBack(); window.goBack(); window.navigate("downloads"); log("new move after back"); return
            }
            restart()
        }
    }
    Timer {
        id: rewatchStep
        interval: 7000
        property int step: 0
        onTriggered: {
            const page = browse.currentItem
            const d = page.details
            const p = player.item ? player.item.mpvPlayer : null
            const log = tag => console.log("[rewatch] " + tag + ": watched=" + d.watchedCount + " hasProgress=" + d.hasProgress
                                           + " resume=" + d.resumeNumber + " at=" + Math.round(d.resumePosition))
            switch (step++) {
            case 0: log("before"); page.play(0); interval = 9000; restart(); break
            case 1: p.seek(p.duration * 0.95); interval = 4000; restart(); break
            case 2: p.paused = true; interval = 1500; restart(); break
            case 3: player.item.close(); log("after 95%"); d.resetProgress(); log("after reset"); break
            }
        }
    }
    Timer {
        id: resumeStep
        interval: 7000
        property int step: 0
        onTriggered: {
            const d = browse.currentItem.details
            if (step === 0) {
                console.log("[resume] hasProgress=" + d.hasProgress + " index=" + d.resumeIndex + " number=" + d.resumeNumber
                            + " position=" + d.resumePosition + " watched=" + d.watchedCount)
                browse.currentItem.startEpisode(browse.currentItem.resume)
                step = 1
                restart()
            } else {
                const p = player.item ? player.item.mpvPlayer : null
                console.log("[resume] player position=" + (p ? Math.round(p.position) : -1) + " duration=" + (p ? Math.round(p.duration) : -1))
            }
        }
    }
    Timer {
        id: home
        interval: 6000
        property int step: 0
        // also logs the state at each step: [gohome] depth=... (QT_FORCE_STDERR_LOGGING=1)
        onTriggered: {
            const state = () => console.log("[gohome] depth=" + browse.depth + " section=" + window.section
                + " query='" + Catalog.query + "' sort=" + Catalog.sort + " kinds=" + JSON.stringify(Catalog.kinds)
                + " filters=" + Catalog.activeFilterCount + " favorites=" + Catalog.favoritesMode
                + " results=" + Catalog.results.count + " loading=" + Catalog.loading)
            if (step === 0) { window.openDetails(0); state(); step = 1; restart() }
            else if (step === 1) { window.navigate("catalog"); state(); step = 2; restart() }
            else state()
        }
    }
}
