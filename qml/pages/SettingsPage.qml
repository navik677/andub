import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Andub

Flickable {
    id: page
    readonly property int side: width >= 1280 ? 40 : (width < 860 ? 18 : 28)
    contentHeight: column.implicitHeight + 64
    clip: true
    boundsBehavior: Flickable.StopAtBounds

    component Section: ColumnLayout {
        id: section
        property string title
        default property alias content: body.data
        Layout.fillWidth: true
        spacing: 14
        Text {
            text: section.title
            color: Theme.text
            font.pixelSize: Theme.fontLg
            font.weight: Font.Bold
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: body.implicitHeight + 8
            radius: Theme.radiusXl
            color: Theme.surface
            border.width: 1
            border.color: Theme.line
            ColumnLayout {
                id: body
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.topMargin: 4
                spacing: 0
            }
        }
    }

    component SettingRow: RowLayout {
        id: settingRow
        property string label
        property string hint
        default property alias control: slot.data
        Layout.fillWidth: true
        Layout.leftMargin: 18
        Layout.rightMargin: 14
        Layout.topMargin: 12
        Layout.bottomMargin: 12
        spacing: 16
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 3
            Text {
                text: settingRow.label
                color: Theme.text
                font.pixelSize: Theme.fontMd
                font.weight: Font.DemiBold
            }
            Text {
                Layout.fillWidth: true
                visible: text !== ""
                text: settingRow.hint
                color: Theme.textMuted
                font.pixelSize: Theme.fontSm
                wrapMode: Text.Wrap
            }
        }
        Item {
            id: slot
            implicitWidth: childrenRect.width
            implicitHeight: childrenRect.height
        }
    }

    component Divider: Rectangle {
        Layout.fillWidth: true
        Layout.leftMargin: 18
        height: 1
        color: Theme.line
    }

    ColumnLayout {
        id: column
        x: page.side
        y: 24
        width: Math.min(page.width - page.side * 2, 760)
        spacing: 28

        Text {
            text: "Налаштування"
            color: Theme.text
            font.pixelSize: Theme.fontXxl
            font.weight: Font.Bold
            font.letterSpacing: -0.4
        }

        Section {
            title: "Вигляд"
            SettingRow {
                label: "Тема"
                Segmented {
                    model: [{ label: "Темна", value: "dark" }, { label: "OLED", value: "oled" }, { label: "Світла", value: "light" }]
                    value: Settings.theme
                    onActivated: v => Settings.theme = v
                }
            }
            Divider {}
            SettingRow {
                label: "Акцентний колір"
                hint: "Кнопки, прогрес перегляду, активні елементи"
                Row {
                    spacing: 10
                    Repeater {
                        model: Theme.accents
                        Rectangle {
                            required property var modelData
                            readonly property bool selected: Settings.accent.toLowerCase() === modelData.value
                            width: 28; height: 28; radius: 14
                            color: modelData.value
                            border.width: selected ? 3 : 0
                            border.color: Theme.surface
                            Rectangle {
                                anchors.fill: parent
                                anchors.margins: -3
                                radius: width / 2
                                color: "transparent"
                                border.width: 2
                                border.color: parent.selected ? parent.color : "transparent"
                            }
                            HoverHandler { id: sw; cursorShape: Qt.PointingHandCursor }
                            AppToolTip { visible: sw.hovered; text: modelData.name }
                            TapHandler { onTapped: Settings.accent = modelData.value }
                        }
                    }
                }
            }
        }

        Section {
            title: "Спільний перегляд"
            SettingRow {
                visible: !WatchParty.active
                label: "Приєднатися за посиланням"
                hint: "Вставте посилання або код кімнати, який вам надіслали. Свою кімнату можна створити в плеєрі кнопкою «Разом»"
                RowLayout {
                    spacing: 8
                    T.TextField {
                        id: joinField
                        implicitWidth: 230
                        implicitHeight: 36
                        leftPadding: 12
                        rightPadding: 12
                        color: Theme.text
                        selectionColor: Theme.accentSoft
                        selectedTextColor: Theme.text
                        font.pixelSize: Theme.fontSm + 1
                        verticalAlignment: TextInput.AlignVCenter
                        selectByMouse: true
                        onAccepted: joinButton.clicked()
                        onTextEdited: joinError.visible = false
                        background: Rectangle {
                            radius: Theme.radius
                            color: Theme.dark ? Theme.surfaceHi : Theme.surface
                            border.width: joinField.activeFocus ? 1.5 : 1
                            border.color: joinField.activeFocus ? Theme.accent : Theme.lineStrong
                            Text {
                                x: joinField.leftPadding
                                anchors.verticalCenter: parent.verticalCenter
                                visible: joinField.text.length === 0
                                text: "Посилання або код"
                                color: Theme.textFaint
                                font: joinField.font
                            }
                        }
                    }
                    AppButton {
                        id: joinButton
                        compact: true
                        kind: "primary"
                        text: "Приєднатися"
                        onClicked: {
                            if (WatchParty.join(joinField.text)) joinField.clear()
                            else joinError.visible = true
                        }
                    }
                }
            }
            Text {
                id: joinError
                visible: false
                Layout.leftMargin: 18
                Layout.bottomMargin: 12
                text: "У тексті немає коду кімнати"
                color: Theme.danger
                font.pixelSize: Theme.fontSm
            }
            ColumnLayout {
                visible: WatchParty.active
                Layout.fillWidth: true
                Layout.leftMargin: 18
                Layout.rightMargin: 14
                Layout.topMargin: 14
                Layout.bottomMargin: 14
                spacing: 12
                PartyStatus { Layout.fillWidth: true }
                RowLayout {
                    spacing: 8
                    AppButton { compact: true; kind: "primary"; iconName: "copy"; text: "Скопіювати посилання"; onClicked: WatchParty.copyLink() }
                    AppButton { compact: true; kind: "ghost"; iconName: "sign-out"; text: "Вийти з кімнати"; onClicked: WatchParty.leave() }
                }
            }
        }

        Section {
            title: "Відтворення"
            SettingRow {
                label: "Плеєр"
                hint: Settings.externalPlayer ? "Серії відкриваються в окремому вікні mpv" : "Серії відтворюються всередині застосунку"
                Segmented {
                    model: [{ label: "Вбудований", value: false }, { label: "mpv", value: true }]
                    value: Settings.externalPlayer
                    onActivated: v => Settings.externalPlayer = v
                }
            }
            Divider {}
            SettingRow {
                label: "Пропуск опенінгу й ендінгу"
                hint: Settings.autoSkip ? "Перемотуються самі там, де джерело вказало їхній час. У кімнаті з іншими глядачами лишається кнопка"
                                        : "Кнопка з'являється, поки вони грають, якщо джерело вказало їхній час"
                Segmented {
                    model: [{ label: "Кнопка", value: false }, { label: "Автоматично", value: true }]
                    value: Settings.autoSkip
                    onActivated: v => Settings.autoSkip = v
                }
            }
            Divider {}
            SettingRow {
                label: "Якість відео"
                hint: "Якщо в серії такої немає, береться найближча нижча"
                Segmented {
                    model: [{ label: "Найкраща", value: "" }, { label: "1080p", value: "1080p" }, { label: "720p", value: "720p" }, { label: "480p", value: "480p" }]
                    value: Settings.quality
                    onActivated: v => Settings.quality = v
                }
            }
            Divider {}
            SettingRow {
                label: "Апскейл у вбудованому плеєрі"
                hint: Settings.shadersAvailable
                      ? "Покращення картинки на відеокарті. Помітно, коли вікно більше за відео, найкраще у повноекранному режимі."
                      : "Файли шейдерів не знайдено, апскейл недоступний."
                AppButton {
                    compact: true
                    enabled: Settings.shadersAvailable
                    iconName: "sparkle"
                    text: Settings.upscalerName(Settings.upscaler)
                    onClicked: upMenu.open()
                    MenuSheet {
                        id: upMenu
                        y: parent.height + 6
                        x: parent.width - width
                        value: Settings.upscaler
                        model: Settings.upscalerProfiles.map(p => ({ label: p.name, value: p.id }))
                        onPicked: v => Settings.upscaler = v
                    }
                }
            }
        }

        Section {
            title: "Сповіщення"
            SettingRow {
                label: "Нові серії"
                hint: "Поки Andub відкрито, він раз на кілька годин перевіряє тайтли зі списків «Улюблені» та «Дивлюся»"
                Segmented {
                    model: [{ label: "Увімкнено", value: true }, { label: "Вимкнено", value: false }]
                    value: Settings.episodeNews
                    onActivated: v => Settings.episodeNews = v
                }
            }
        }

        Section {
            title: "Клавіші плеєра"
            GridLayout {
                Layout.fillWidth: true
                Layout.margins: 18
                columns: page.width < 700 ? 1 : 2
                columnSpacing: 32
                rowSpacing: 12
                Repeater {
                    model: [
                        ["Пробіл", "Пауза"], ["← →", "Перемотка на 10 с"],
                        ["↑ ↓", "Гучність"], ["M", "Вимкнути звук"],
                        ["S", "Пропустити опенінг"], ["N / P", "Наступна / попередня серія"],
                        ["F", "Повний екран"], ["Ctrl+U", "Змінити апскейл"],
                        ["[  ]", "Швидкість відтворення"], ["I", "Міні-плеєр"]
                    ]
                    RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: 12
                        Rectangle {
                            Layout.preferredWidth: 64
                            Layout.preferredHeight: 26
                            radius: Theme.radiusSm
                            color: Theme.surfaceHi
                            border.width: 1
                            border.color: Theme.line
                            Text {
                                anchors.centerIn: parent
                                text: modelData[0]
                                color: Theme.text
                                font.pixelSize: Theme.fontXs
                                font.weight: Font.Bold
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            text: modelData[1]
                            color: Theme.textMuted
                            font.pixelSize: Theme.fontSm
                        }
                    }
                }
            }
        }

        Section {
            title: "Про застосунок"
            SettingRow {
                label: "Тека завантажень"
                hint: Settings.downloadsPath
                AppButton {
                    compact: true
                    iconName: "folder-open"
                    text: "Відкрити"
                    onClicked: Settings.openFolder(Settings.downloadsPath)
                }
            }
            Divider {}
            SettingRow {
                label: "Andub " + Settings.version
                hint: {
                    switch (Updater.state) {
                    case "checking": return "Перевіряю оновлення…"
                    case "current": return "Встановлено найновішу версію"
                    case "downloading": return "Завантажую версію " + Updater.version + "…"
                    case "ready": return "Версія " + Updater.version + " готова до встановлення"
                    case "available": return "Є версія " + Updater.version
                    case "failed": return Updater.error
                    }
                    return "Відтворення через libmpv, інтерфейс на Qt Quick"
                }
                AppButton {
                    compact: true
                    kind: Updater.state === "ready" ? "primary" : "secondary"
                    enabled: Updater.state !== "checking" && Updater.state !== "downloading"
                    iconName: Updater.state === "ready" ? "" : "arrow-clockwise"
                    text: Updater.state === "ready" ? "Оновити й перезапустити"
                          : Updater.state === "available" ? "Сторінка релізу" : "Перевірити оновлення"
                    onClicked: Updater.state === "ready" ? Updater.apply()
                               : Updater.state === "available" ? Updater.openPage() : Updater.check()
                }
            }
            Divider {}
            SettingRow {
                label: "Автоматичні оновлення"
                hint: Updater.installed ? "Нова версія з GitHub завантажується у фоні; встановлення запускаєте ви"
                                        : "Портативна версія сама не оновлюється, лише повідомляє про нову"
                Segmented {
                    model: [{ label: "Увімкнено", value: true }, { label: "Вимкнено", value: false }]
                    value: Updater.automatic
                    onActivated: v => Updater.automatic = v
                }
            }
            Divider {}
            SettingRow {
                label: "Автор"
                hint: "github.com/navik677"
                AppButton {
                    compact: true
                    iconName: "github-logo"
                    text: "GitHub"
                    tip: "Відкрити профіль у браузері"
                    onClicked: Qt.openUrlExternally("https://github.com/navik677")
                }
            }
        }
    }
}
