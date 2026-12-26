import QtQuick
import QtQuick.Layouts
import Andub

// Poster grid for the provider catalog and for favorites.
Item {
    id: page
    signal openAnime(int row)
    signal openRecent(string key, bool play)
    // Front page: nothing searched or filtered, so the watched rows are shown
    readonly property bool frontPage: !favorites && Catalog.query === "" && Catalog.activeFilterCount === 0

    readonly property bool favorites: Catalog.favoritesMode
    readonly property bool everywhere: !favorites && Catalog.providerIndex < 0
    readonly property bool narrow: width < 860
    readonly property int side: width >= 1280 ? 40 : (narrow ? 18 : 28)
    property string ambientPoster: ""
    property double entranceStart: 0

    Connections {
        target: Catalog
        // Back/forward restores the query from history: show it in the field
        function onQueryChanged() {
            if (search.text !== Catalog.query) {
                searchDebounce.stop()
                search.text = Catalog.query
            }
        }
        function onGenerationChanged() {
            page.entranceStart = Date.now()
            grid.toTop()
            if (Catalog.results.count > 0 && !page.ambientPoster)
                page.ambientPoster = grid.posterAt(0)
        }
    }

    Backdrop {
        width: parent.width
        height: 460
        poster: page.ambientPoster
    }

    Timer {
        id: hoverDebounce
        interval: 140
        property string pending
        onTriggered: page.ambientPoster = pending
    }

    // Countdowns to new episodes, only in the viewer's lists
    property double now: Date.now()
    Timer {
        interval: 30000
        repeat: true
        triggeredOnStart: true
        running: page.favorites && page.visible
        onTriggered: { page.now = Date.now(); Schedule.loadLists() }
    }
    function countdown(key) {
        const n = Schedule.revision >= 0 ? Schedule.next(key) : ({})
        if (n.at === undefined) return ""
        const left = (n.at - now) / 1000
        return "Серія " + n.episode + " · " + (left > 0 ? Theme.countdown(left, true) : "вийшла")
    }

    // Typing debounce: the request goes out once the user pauses
    Timer {
        id: searchDebounce
        interval: 350
        onTriggered: Catalog.query = search.text
    }

    ColumnLayout {
        id: header
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: page.side
        anchors.rightMargin: page.side
        anchors.topMargin: 24
        spacing: 16

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Text {
                visible: !page.narrow
                text: page.favorites ? "Мої списки" : "Каталог"
                color: Theme.text
                font.pixelSize: Theme.fontXxl
                font.weight: Font.Bold
                font.letterSpacing: -0.4
            }
            Text {
                visible: !page.narrow && page.favorites && Catalog.results.count > 0
                Layout.alignment: Qt.AlignBaseline
                text: Catalog.results.count
                color: Theme.textFaint
                font.pixelSize: Theme.fontXl
                font.weight: Font.Bold
            }
            Item { Layout.fillWidth: true }

            AppButton {
                id: sortButton
                visible: !page.everywhere
                readonly property var options: {
                    const sp = Catalog.support
                    return [
                        { label: "Як на сайті", value: 0, ok: true },
                        { label: "Нещодавно оновлені", value: 1, ok: sp.sortUpdated > 0 },
                        { label: "За рейтингом", value: 2, ok: sp.sortRating > 0 },
                        { label: "Спершу новіші", value: 3, ok: sp.sortYear > 0 },
                        { label: "Спершу старіші", value: 4, ok: sp.sortYear > 0 },
                        { label: "За назвою", value: 5, ok: sp.sortTitle > 0 },
                    ].filter(o => o.ok)
                }
                readonly property string label: {
                    for (const o of options) if (o.value === Catalog.sort) return o.label
                    return "Як на сайті"
                }
                kind: "secondary"
                iconName: "arrows-down-up"
                text: page.narrow ? "" : label
                tip: page.narrow ? "Сортування: " + label : "Сортування"
                implicitHeight: 42
                onClicked: sortMenu.open()

                MenuSheet {
                    id: sortMenu
                    y: parent.height + 6
                    x: parent.width - width
                    title: "Сортування"
                    value: Catalog.sort
                    model: sortButton.options
                    onPicked: v => Catalog.sort = v
                }
            }

            AppButton {
                id: filterButton
                visible: !page.everywhere
                kind: Catalog.activeFilterCount > 0 ? "primary" : "secondary"
                iconName: "funnel"
                text: page.narrow ? "" : (Catalog.activeFilterCount > 0 ? "Фільтри · " + Catalog.activeFilterCount : "Фільтри")
                tip: page.narrow ? "Фільтри" : ""
                implicitHeight: 42
                onClicked: filterPanel.open()
            }
        }

        // Provider switcher with the search field at its end
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            ListView {
                id: providers
                visible: !page.favorites
                Layout.fillWidth: true
                Layout.preferredHeight: 34
                orientation: ListView.Horizontal
                spacing: 8
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: ["Усі джерела"].concat(Catalog.providers)
                currentIndex: Catalog.providerIndex + 1
                delegate: Chip {
                    required property string modelData
                    required property int index
                    text: modelData
                    checked: index - 1 === Catalog.providerIndex
                    onClicked: {
                        Catalog.providerIndex = index - 1
                        if (index === 0) page.focusSearch()
                    }
                }
            }
            ListView {
                visible: page.favorites
                Layout.fillWidth: true
                Layout.preferredHeight: 34
                orientation: ListView.Horizontal
                spacing: 8
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: [{ label: "Усі", value: "", count: Library.total }].concat(Library.lists)
                delegate: Chip {
                    required property var modelData
                    text: modelData.label + (modelData.count > 0 ? "  " + modelData.count : "")
                    checked: modelData.value === Catalog.savedList
                    onClicked: Catalog.savedList = modelData.value
                }
            }

            SearchField {
                id: search
                compact: true
                shortcutHint: page.narrow ? "" : "Ctrl K"
                Layout.alignment: Qt.AlignVCenter
                Layout.preferredWidth: page.narrow ? 200 : Math.min(400, Math.max(260, page.width * 0.3))
                placeholderText: page.favorites ? "Пошук у списках" : page.everywhere ? "Пошук по всіх джерелах" : "Пошук аніме"
                text: Catalog.query
                onTextEdited: searchDebounce.restart()
                onAccepted: { searchDebounce.stop(); Catalog.query = text }
                onCleared: { searchDebounce.stop(); Catalog.query = "" }
            }
        }

        // Active filters, each removable on its own
        Flow {
            id: activeFilters
            Layout.fillWidth: true
            visible: tokens.length > 0
            spacing: 6
            readonly property var tokens: {
                const t = []
                const seasons = ["", "Зима", "Весна", "Літо", "Осінь"]
                const kinds = ["", "ТБ-серіал", "Фільм", "OVA", "ONA", "Спешл"]
                const sp = Catalog.support
                if (sp.years > 0 && (Catalog.yearFrom || Catalog.yearTo)) {
                    const l = Catalog.yearFrom, u = Catalog.yearTo
                    t.push({ label: l && u ? (l === u ? String(l) : l + "–" + u) : (l ? "з " + l : "до " + u), key: "years" })
                }
                if (sp.season > 0 && Catalog.season) t.push({ label: seasons[Catalog.season], key: "season" })
                if (sp.kinds > 0) for (const k of Catalog.kinds) t.push({ label: kinds[k], key: "kind", value: k })
                if (sp.airing > 0 && Catalog.airing) t.push({ label: Catalog.airing === 1 ? "Онґоїнґ" : "Завершений", key: "airing" })
                if (sp.age > 0 && Catalog.maxAge) t.push({ label: "До " + Catalog.maxAge + "+", key: "age" })
                const sel = sp.genresMulti ? Catalog.selectedGenres : Catalog.selectedGenres.slice(0, 1)
                for (const g of sel) {
                    let label = g
                    for (const x of Catalog.genres) if (x.value === g) label = x.label
                    t.push({ label: label, key: "genre", value: g })
                }
                return t
            }
            function remove(tok) {
                switch (tok.key) {
                case "years": Catalog.yearFrom = 0; Catalog.yearTo = 0; break
                case "season": Catalog.season = 0; break
                case "kind": Catalog.toggleKind(tok.value); break
                case "airing": Catalog.airing = 0; break
                case "age": Catalog.maxAge = 0; break
                case "genre": Catalog.toggleGenre(tok.value); break
                }
            }

            Repeater {
                model: activeFilters.tokens
                Chip {
                    id: tokenChip
                    required property var modelData
                    small: true
                    checkable: false
                    checked: true
                    text: modelData.label + "   ✕"
                    onClicked: activeFilters.remove(modelData)
                }
            }
            Chip {
                small: true
                checkable: false
                visible: activeFilters.tokens.length > 1
                text: "Скинути все"
                onClicked: Catalog.resetFilters()
            }
        }
    }

    // Thin indeterminate bar while a new result set is loading over an old one
    Rectangle {
        id: refreshBar
        anchors.top: header.bottom
        anchors.topMargin: 14
        x: page.side
        width: page.width - page.side * 2
        height: 2
        radius: 1
        color: Theme.line
        clip: true
        visible: Catalog.loading && Catalog.results.count > 0
        Rectangle {
            width: parent.width * 0.3
            height: parent.height
            radius: 1
            color: Theme.accent
            NumberAnimation on x {
                from: -refreshBar.width * 0.3
                to: refreshBar.width
                duration: 1100
                loops: Animation.Infinite
                running: refreshBar.visible
            }
        }
    }

    GridView {
        id: grid
        anchors.top: header.bottom
        anchors.topMargin: 6
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        leftMargin: page.side
        rightMargin: page.side - gap
        topMargin: 18  // room for the hover ring and lift of the first row (the view clips)
        bottomMargin: 32
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        cacheBuffer: 1200
        model: Catalog.results
        visible: Catalog.results.count > 0
        opacity: Catalog.loading ? 0.45 : 1
        Behavior on opacity { NumberAnimation { duration: Theme.durMed } }

        readonly property int gap: page.narrow ? 14 : 22
        readonly property int minCard: page.narrow ? 140 : 168
        readonly property int columns: Math.max(2, Math.floor((width - leftMargin - rightMargin + 0) / (minCard + gap)))
        cellWidth: Math.floor((width - leftMargin - rightMargin) / columns)
        cellHeight: Math.round((cellWidth - gap) * 1.45) + 78 + gap

        function toTop() { contentY = originY - topMargin }
        function posterAt(row) {
            const item = itemAtIndex(row)
            return item ? item.posterUrl : ""
        }

        // Load the next page near the bottom, and also when a page doesn't even
        // fill the view (AniTube lists 11 titles per page, AniStar 9): then
        // there is nothing to scroll and the check must run on its own.
        function maybeLoadMore() {
            if (Catalog.hasMore && !Catalog.loading && !Catalog.loadingMore
                    && contentY - originY + height > contentHeight - cellHeight * 2)
                Catalog.loadMore()
        }
        onContentYChanged: maybeLoadMore()
        onContentHeightChanged: Qt.callLater(maybeLoadMore)
        onHeightChanged: Qt.callLater(maybeLoadMore)
        Connections {
            target: Catalog
            function onStateChanged() { Qt.callLater(grid.maybeLoadMore) }
        }

        header: Item {
            width: grid.width - grid.leftMargin - page.side
            height: page.frontPage && rows.implicitHeight > 0 ? rows.implicitHeight + 26 : 0
            clip: height === 0   // not "visible": a hidden layout measures zero and would stay hidden
            ColumnLayout {
                id: rows
                width: parent.width
                spacing: 22
                RecentRow {
                    Layout.fillWidth: true
                    title: "Продовжити перегляд"
                    model: Recent.continueWatching
                    onPicked: key => page.openRecent(key, true)
                    onRemoved: key => Recent.remove(key)
                }
                RecentRow {
                    Layout.fillWidth: true
                    title: "Ви дивились"
                    resumable: false
                    model: Recent.watched
                    onPicked: key => page.openRecent(key, false)
                    onRemoved: key => Recent.remove(key)
                }
                Text {
                    visible: Recent.continueWatching.length + Recent.watched.length > 0
                    text: "Усі тайтли"
                    color: Theme.text
                    font.pixelSize: Theme.fontXl
                    font.weight: Font.Bold
                }
            }
            // The header appears or grows above the first row: keep the top in view
            property real lastHeight: 0
            onHeightChanged: {
                if (grid.contentY <= -lastHeight + 40) Qt.callLater(grid.toTop)
                lastHeight = height
            }
        }

        delegate: Item {
            id: cell
            required property int index
            required property string key
            required property string title
            required property string poster
            required property string rating
            required property int year
            required property string status
            required property string ageRating
            required property string providerName
            readonly property string posterUrl: poster

            width: grid.cellWidth
            height: grid.cellHeight

            AnimeCard {
                width: parent.width - grid.gap
                title: cell.title
                poster: cell.poster
                rating: cell.rating
                fresh: Library.revision >= 0 ? Library.fresh(cell.key) : 0
                countdown: page.favorites ? page.countdown(cell.key) : ""
                meta: [cell.year > 0 ? cell.year : "",
                       page.favorites || page.everywhere ? cell.providerName : (cell.ageRating || cell.status)]
                      .filter(s => s !== "").join("  ·  ")
                entranceDelay: (Date.now() - page.entranceStart < 600) ? Math.min(cell.index, 20) * 28 : -1
                onClicked: page.openAnime(cell.index)
                onHovered: {
                    hoverDebounce.pending = cell.poster
                    hoverDebounce.restart()
                }
            }
        }

        footer: Item {
            width: grid.width - grid.leftMargin - grid.rightMargin
            height: Catalog.loadingMore ? 72 : 0
            Spinner {
                anchors.centerIn: parent
                running: Catalog.loadingMore
                size: 26
            }
        }
    }

    // First load: skeleton grid in the final layout
    Grid {
        anchors.top: header.bottom
        anchors.topMargin: 24
        x: page.side
        columns: grid.columns
        columnSpacing: grid.gap
        rowSpacing: grid.gap + 78
        visible: Catalog.loading && Catalog.results.count === 0
        Repeater {
            model: grid.columns * 2
            Skeleton {
                width: grid.cellWidth - grid.gap
                height: Math.round(width * 1.45)
                radius: Theme.radiusLg
            }
        }
    }

    EmptyState {
        anchors.centerIn: grid
        visible: !Catalog.loading && Catalog.results.count === 0
        iconName: page.favorites ? "heart" : "magnifying-glass"
        title: {
            if (page.favorites && !Catalog.query && !Catalog.activeFilterCount) return "Тут поки порожньо"
            if (page.everywhere && !Catalog.query) return "Пошук по всіх джерелах"
            return "Нічого не знайдено"
        }
        message: {
            if (page.favorites && !Catalog.query && !Catalog.activeFilterCount)
                return "Додавайте тайтли до списків на їхній сторінці, і вони з'являться тут."
            if (page.everywhere) return Catalog.query ? "Жодне з джерел не знайшло цього тайтлу. Спробуйте іншу назву, наприклад англійську."
                                                      : "Почніть вводити назву, і всі джерела шукатимуть одночасно."
            if (Catalog.query || Catalog.activeFilterCount) return "Спробуйте інший запит або приберіть частину фільтрів. Частину фільтрів джерело перевіряє лише на кількох сторінках, тож прокрутка може знайти ще."
            return "Джерело не відповіло. Можливо, сайт тимчасово недоступний."
        }
        actionText: page.everywhere && !Catalog.query ? "" : page.everywhere ? "Скинути пошук" : (Catalog.query || Catalog.activeFilterCount) ? "Скинути фільтри"
                    : (page.favorites ? "Перейти до каталогу" : "Спробувати ще раз")
        onAction: {
            if (Catalog.query || Catalog.activeFilterCount) {
                search.text = ""
                Catalog.query = ""
                Catalog.resetFilters()
            } else if (page.favorites) {
                Catalog.favoritesMode = false
            } else {
                Catalog.refresh()
            }
        }
    }

    FilterPanel { id: filterPanel }

    // Typing anywhere on the page starts a search
    Keys.onPressed: event => {
        if (event.text.length === 1 && event.text.trim() !== "" && !(event.modifiers & Qt.ControlModifier)) {
            search.forceActiveFocus()
            search.text += event.text
            searchDebounce.restart()
            event.accepted = true
        }
    }
    function focusSearch() { search.forceActiveFocus(); search.selectAll() }
    readonly property alias gridView: grid   // DevDriver
    readonly property alias searchField: search   // DevDriver
    function openFilters() { filterPanel.open() }
    // Back to the front page of the current source (see Catalog.goHome)
    function goHome() {
        searchDebounce.stop()
        search.text = ""
        filterPanel.close()
        grid.toTop()
        Catalog.goHome()
    }
}
