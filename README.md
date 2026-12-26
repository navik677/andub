<div align="center">

<img src="resources/andub.png" width="128" alt="Іконка Andub">

# Andub

**Аніме з українською та російською озвучкою в одному застосунку для Windows**

[![Реліз](https://img.shields.io/github/v/release/navik677/andub?label=%D1%80%D0%B5%D0%BB%D1%96%D0%B7&color=ff6b4a)](https://github.com/navik677/andub/releases/latest)
[![Збірка](https://img.shields.io/github/actions/workflow/status/navik677/andub/build-release.yml?branch=windows-port&label=%D0%B7%D0%B1%D1%96%D1%80%D0%BA%D0%B0)](https://github.com/navik677/andub/actions/workflows/build-release.yml)
[![Завантажень](https://img.shields.io/github/downloads/navik677/andub/total?label=%D0%B7%D0%B0%D0%B2%D0%B0%D0%BD%D1%82%D0%B0%D0%B6%D0%B5%D0%BD%D1%8C)](https://github.com/navik677/andub/releases)
![Windows 10/11](https://img.shields.io/badge/Windows-10%20%7C%2011-0078d4)
![C++20](https://img.shields.io/badge/C%2B%2B-20-00599c)
![Qt 6](https://img.shields.io/badge/Qt-6-41cd52)

### [⬇ Завантажити Andub](https://github.com/navik677/andub/releases/latest/download/Andub-Setup-x86_64.exe)

[Портативна версія](https://github.com/navik677/andub/releases/latest/download/Andub-Windows-x86_64.zip) · [Усі релізи](https://github.com/navik677/andub/releases) · [Клавіші](#клавіші-плеєра) · [Збірка](#збірка-з-вихідного-коду)

<img src="docs/screenshots/home.webp" alt="Головна: «Продовжити перегляд» і каталог">

</div>

## Що вміє

- **8 джерел в одному каталозі:** АніЛібрія, Dream Cast, Shiza Project, AniBaza, AniDub, AniTube (UA), AnimeVost, AniStar.
- **Плеєр усередині:** пропуск опенінгу, швидкість, вибір якості, міні-плеєр, апскейл на відеокарті.
- **Спільний перегляд за посиланням** із чатом і реакціями.
- **Свої списки**, сповіщення про нові серії та таймер до наступної.
- **Завантаження серій** у фоні через `yt-dlp`.
- **Оновлюється сам** із GitHub, файл звіряється за SHA-256.

## Знайти

<table>
<tr>
<td width="50%"><img src="docs/screenshots/search.webp" alt="Пошук по всіх джерелах"></td>
<td width="50%"><img src="docs/screenshots/filters.webp" alt="Панель фільтрів"></td>
</tr>
<tr>
<td valign="top"><b>Пошук скрізь одразу.</b> «Усі джерела» питає всі вісім сайтів паралельно й показує знайдене в міру надходження. Рядок <code>жанр: драма</code> додає фільтр жанру.</td>
<td valign="top"><b>Фільтри й сортування.</b> Роки, сезон, тип, статус, вік, кілька жанрів разом. Чого не вміє сайт, застосунок відбирає сам, догортаючи сторінки.</td>
</tr>
</table>

## Вибрати озвучку

<img src="docs/screenshots/title.webp" alt="Сторінка тайтлу">

На сторінці тайтлу є опис, рейтинг і серії з позначками переглянутого. **«Інша озвучка»** знаходить той самий тайтл в інших джерелах і переносить туди переглянуті серії та місце зупинки. Коли сезон закінчився, Andub запропонує наступний.

Для онґоінґів видно **таймер до наступної серії**: коли вона вийде в Японії (озвучка з'являється пізніше). Той самий відлік є на картках у «Моїх списках». Тайтл розпізнається через Shikimori, час дає AniList; якщо дати ще не оголошено, таймера нема.

## Дивитися

<img src="docs/screenshots/player.webp" alt="Плеєр із кнопкою «Пропустити опенінг»">

- **Опенінги й ендинги** пропускаються кнопкою або автоматично, якщо джерело позначило їхній час. Де позначок нема, `S` перемотує на 85 с.
- **Швидкість** від 0,5 до 2× і **якість** перемикаються прямо в плеєрі.
- **Апскейл у реальному часі:** FSR 1.0, FSRCNNX, Anime4K, Anime4K HQ.
- **Наступна серія** вмикається сама, а перегляд продовжується з місця зупинки.
- Клавіші працюють і в кириличній розкладці.

<table>
<tr>
<td width="42%"><img src="docs/screenshots/mini.webp" alt="Міні-плеєр"></td>
<td><b>Міні-плеєр.</b> Клавіша <kbd>I</kbd> згортає відео в невелике вікно поверх інших, щоб дивитися паралельно з роботою.</td>
</tr>
</table>

## Дивитися разом

<img src="docs/screenshots/together.webp" alt="Спільний перегляд: чат і реакції поверх відео">

Кнопка **«Разом»** створює кімнату. Хто відкриє посилання, побачить ту саму серію з того ж місця.

- Пауза, перемотка, швидкість і перемикання серій діють для всіх, і видно, хто це зробив.
- Чат і реакції показуються поверх відео.
- Якщо в когось відео завантажується, решта чекає, але не довше 30 секунд.

<details>
<summary>Як це влаштовано і що бачать сторонні</summary>

Кожен дивиться свою копію відео, а кімната передає лише повідомлення: що й де грає, імена, чат. Вони йдуть через публічний ретранслятор [ntfy.sh](https://ntfy.sh), зашифровані AES-256-GCM. Ключ виводиться з коду в посиланні, тому посилання варто давати лише тим, кого кличете. Частина посилання з кодом на сервер сторінки не надсилається.

Посилання відкриває сторінку на GitHub Pages, а вона запускає Andub через `andub://`. Це працює у встановленій версії; у портативній вставте код у «Налаштування → Спільний перегляд».

</details>

## Не губити

<table>
<tr>
<td width="50%"><img src="docs/screenshots/lists.webp" alt="Мої списки з позначками нових серій"></td>
<td width="50%"><img src="docs/screenshots/light.webp" alt="Світла тема"></td>
</tr>
<tr>
<td valign="top"><b>Мої списки.</b> «Улюблені», «Дивлюся», «Заплановано», «Кинув». Поки Andub запущений, він перевіряє нові серії в «Улюблених» і «Дивлюся», ставить позначку «+1 серія» і показує сповіщення Windows.</td>
<td valign="top"><b>Оформлення.</b> Темна, OLED або світла тема й п'ять акцентних кольорів.</td>
</tr>
</table>

## Клавіші плеєра

| Клавіша | Дія | Клавіша | Дія |
|---|---|---|---|
| <kbd>Пробіл</kbd> | Пауза | <kbd>N</kbd> / <kbd>P</kbd> | Наступна / попередня серія |
| <kbd>←</kbd> / <kbd>→</kbd> | Перемотка на 10 с | <kbd>[</kbd> / <kbd>]</kbd> | Повільніше / швидше |
| <kbd>↑</kbd> / <kbd>↓</kbd> | Гучність | <kbd>I</kbd> | Міні-плеєр |
| <kbd>M</kbd> | Вимкнути звук | <kbd>F</kbd>, <kbd>F11</kbd>, подвійний клік | Повний екран |
| <kbd>S</kbd> | Пропустити опенінг чи ендинг | <kbd>Ctrl</kbd>+<kbd>U</kbd> | Змінити апскейл |
| <kbd>Enter</kbd> | Чат у кімнаті | <kbd>Esc</kbd> | Вийти з повного екрана / закрити плеєр |

## Встановлення

1. Завантажте [`Andub-Setup-x86_64.exe`](https://github.com/navik677/andub/releases/latest/download/Andub-Setup-x86_64.exe) і запустіть. Права адміністратора не потрібні.
2. Або розпакуйте [портативну версію](https://github.com/navik677/andub/releases/latest/download/Andub-Windows-x86_64.zip) і запустіть `andub.exe`.

Потрібна Windows 10 або 11 (x64). Qt, libmpv, `mpv.exe`, `yt-dlp.exe` і runtime MSVC вже в комплекті.

<details>
<summary>Тихе встановлення, старі версії, де лежать дані</summary>

- **Тихо:** `Andub-Setup-x86_64.exe /quiet`. `DESKTOP_SHORTCUT=0` пропускає ярлик на робочому столі, `INSTALLFOLDER="..."` задає теку. Типова тека: `%LOCALAPPDATA%\Programs\Andub`.
- **Версії 1.x і 2.0** (інсталятор NSIS): інсталятор попросить спершу видалити їх у «Параметри → Програми». Списки, історія й налаштування залишаться.
- **Дані:** налаштування, списки та історія в `%LOCALAPPDATA%\anime-gui`, кеш постерів у `%LOCALAPPDATA%\cache\anime-gui`, завантажені серії в `Завантаження\Anime`.

</details>

## Збірка з вихідного коду

Ядро на **C++20** (MSVC), інтерфейс на **Qt 6 Quick (QML)**, відео через **libmpv**, мережа через вбудований у Windows **WinHTTP**.

<details>
<summary>Що потрібно і як зібрати</summary>

Потрібні:
- **Visual Studio 2022** або **Build Tools for Visual Studio 2022** з робочим навантаженням «Desktop development with C++»;
- **Qt 6.6+** для `msvc2022_64` з модулем `qtimageformats`;
- **CMake 3.21+**. WiX Toolset для інсталятора скрипт завантажує сам.

```powershell
winget install Microsoft.VisualStudio.2022.BuildTools Kitware.CMake
pip install aqtinstall
python -m aqt install-qt windows desktop 6.10.3 win64_msvc2022_64 -m qtimageformats -O $HOME\Qt
.\scripts\build_windows.ps1
```

Скрипт сам знаходить Visual Studio і Qt у `%USERPROFILE%\Qt` (або візьміть `-QtDir`), а `scripts/fetch_deps.ps1`
завантажує в `third_party\` готовий libmpv і `mpv.exe` ([shinchiro/mpv-winbuild-cmake](https://github.com/shinchiro/mpv-winbuild-cmake)),
а також `yt-dlp.exe` і WiX Toolset 6. Що виходить у `dist\`:
- `Andub\`: готова тека з програмою;
- `Andub-Windows-x86_64.zip`: портативна версія;
- `Andub-Setup-x86_64.exe`: інсталятор одним файлом. Це WiX-бандл, усередині якого MSI-пакет (`installer/Package.wxs`, `installer/Bundle.wxs`).

`-Tests` додає тестові програми (`test_core`, `test_providers`, ...), `-NoInstaller` пропускає інсталятор.
CI (`.github/workflows/build-release.yml`) робить те саме на `windows-2022` і публікує реліз для тегів `v*`.

</details>

<details>
<summary>Структура проєкту</summary>

```
andub/
├── CMakeLists.txt
├── src/
│   ├── main.cpp            # запуск Qt, OpenGL для сцени, шрифт, постер-провайдер
│   ├── app/                # міст C++ ↔ QML: Catalog, Details, PlayerSession,
│   │                       # Downloads, Settings, MpvPlayer (libmpv у Qt Quick), моделі списків
│   ├── models/             # Anime, Episode, Stream
│   ├── providers/          # джерела озвучки
│   ├── services/           # кеш постерів, історія, улюблені, завантаження, апскейлер
│   └── utils/              # HTTP (WinHTTP), JSON, Kodik, шляхи, рядки, mpv/yt-dlp
├── qml/
│   ├── Main.qml            # вікно, навігація, плеєр поверх усього
│   ├── Theme.qml           # дизайн-токени: кольори, радіуси, шрифти, анімації
│   ├── components/         # кнопки, картки, сітка серій, шкала перемотки, тости...
│   └── pages/              # Каталог, Тайтл, Плеєр, Завантаження, Налаштування
├── resources/
│   ├── fonts/              # Manrope (OFL)
│   ├── icons/              # Phosphor Icons (MIT)
│   └── shaders/            # шейдери апскейлу
├── installer/              # MSI (WiX) і бандл Setup.exe
├── scripts/                # build_windows.ps1, fetch_deps.ps1
└── third_party/            # libmpv, mpv.exe, yt-dlp.exe (завантажуються, не в git)
```

</details>

## Ліцензія

MIT. Сторонні ресурси мають власні ліцензії:
- шрифт Manrope: SIL OFL 1.1 (`resources/fonts/OFL-manrope.txt`);
- іконки Phosphor: MIT (`resources/icons/LICENSE-phosphor.txt`);
- шейдери в `resources/shaders/`: FSR (MIT, AMD), Anime4K (MIT, див. `Anime4K_LICENSE`), FSRCNNX (LGPLv3), adaptive-sharpen (BSD-2-Clause).
