#include "updater.hpp"
#include "../services/player_service.hpp"
#include "../utils/http_client.hpp"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QQmlEngine>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QtConcurrent/QtConcurrentRun>
#include <QFuture>

namespace anime::app {

// A plain download, not counted against the API's 60 requests an hour per
// address, which anything else on the network can use up
static constexpr auto MANIFEST_URL = "https://github.com/navik677/andub/releases/latest/download/update.json";
static constexpr auto API_URL = "https://api.github.com/repos/navik677/andub/releases/latest";
static constexpr auto DOWNLOAD_PREFIX = "https://github.com/navik677/andub/releases/download/";

static QString sha256_of(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    QCryptographicHash h(QCryptographicHash::Sha256);
    if (!h.addData(&f)) return {};
    return QString::fromLatin1(h.result().toHex());
}

Updater* Updater::instance() {
    static auto* u = new Updater();
    return u;
}

Updater* Updater::create(QQmlEngine*, QJSEngine*) {
    QQmlEngine::setObjectOwnership(instance(), QQmlEngine::CppOwnership);
    return instance();
}

Updater::Updater() {
    automatic_ = PlayerService::get_setting("auto_update", "1") != "0";
    // Written by the MSI (installer/Package.wxs)
    const QString dir = QSettings(QStringLiteral("HKEY_CURRENT_USER\\Software\\Andub"), QSettings::NativeFormat)
                            .value(QStringLiteral("InstallDir")).toString();
    installed_ = !dir.isEmpty() && QDir(dir) == QDir(QCoreApplication::applicationDirPath());
    if (automatic_) QTimer::singleShot(6000, this, &Updater::check);
}

void Updater::set(const QString& state, const QString& error) {
    state_ = state;
    error_ = error;
    emit stateChanged();
}

void Updater::setAutomatic(bool on) {
    if (on == automatic_) return;
    automatic_ = on;
    PlayerService::set_setting("auto_update", on ? "1" : "0");
    emit automaticChanged();
}

void Updater::check() {
    if (state_ == QLatin1String("checking") || state_ == QLatin1String("downloading") || state_ == QLatin1String("ready")) return;
    set(QStringLiteral("checking"));
    const std::string current = QCoreApplication::applicationVersion().toStdString();
    struct Result {
        UpdateInfo info;
        QString error;
    };
    QtConcurrent::run([current]() -> Result {
        auto m = http::Client::get(MANIFEST_URL, {{"User-Agent", "Andub/" + current}}, 20);
        if (m.success()) {
            try {
                return {parse_manifest(m.body, current, DOWNLOAD_PREFIX), {}};
            } catch (...) {
            }
        }
        // Releases before 2.6.1 have no update.json
        auto r = http::Client::get(API_URL, {{"Accept", "application/vnd.github+json"}, {"User-Agent", "Andub/" + current}}, 20);
        if (r.status_code == 404) return {}; // no releases yet
        if (r.status_code == 403 || r.status_code == 429)
            return {{}, QStringLiteral("GitHub тимчасово обмежив запити з вашої мережі, спробуйте за годину")};
        if (r.status_code == 0) return {{}, QStringLiteral("Немає зв'язку з GitHub")};
        if (!r.success()) return {{}, QStringLiteral("GitHub відповів помилкою %1").arg(r.status_code)};
        try {
            return {parse_release(r.body, current, DOWNLOAD_PREFIX), {}};
        } catch (...) {
            return {{}, QStringLiteral("Незрозуміла відповідь GitHub")};
        }
    }).then(this, [this](Result r) {
        info_ = r.info;
        if (!r.error.isEmpty()) set(QStringLiteral("failed"), r.error);
        else if (!info_.valid()) set(QStringLiteral("current"));
        else if (!installed_ || !info_.installable()) set(QStringLiteral("available"));
        else download();
    });
}

void Updater::download() {
    set(QStringLiteral("downloading"));
    const QString dir = QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation)).filePath(QStringLiteral("andub-update"));
    QDir().mkpath(dir);
    const QString path = QDir(dir).filePath(QStringLiteral("Andub-Setup-%1.exe").arg(version()));
    const QString want = QString::fromStdString(info_.sha256);
    QtConcurrent::run([path, want, url = info_.url]() -> bool {
        if (sha256_of(path) == want) return true; // already downloaded earlier
        const QString part = path + QStringLiteral(".part");
        if (!http::Client::download_file(url, part.toStdString(), 600) || sha256_of(part) != want) {
            QFile::remove(part);
            return false;
        }
        QFile::remove(path);
        return QFile::rename(part, path);
    }).then(this, [this, path](bool ok) {
        if (!ok) {
            set(QStringLiteral("failed"), QStringLiteral("Завантажений файл не пройшов перевірку або не завантажився"));
            return;
        }
        file_ = path;
        set(QStringLiteral("ready"));
    });
}

void Updater::apply() {
    if (state_ != QLatin1String("ready")) return;
    // The file sat in a folder other programs can write to: check it again
    if (sha256_of(file_) != QString::fromStdString(info_.sha256)) {
        QFile::remove(file_);
        set(QStringLiteral("failed"), QStringLiteral("Файл оновлення змінився, завантажте його ще раз"));
        return;
    }
    const QString dir = QDir::toNativeSeparators(QCoreApplication::applicationDirPath());
    const bool desktop = QFile::exists(QDir(QStandardPaths::writableLocation(QStandardPaths::DesktopLocation))
                                           .filePath(QStringLiteral("Andub.lnk")));
    // cmd waits for the installer, then starts the new version. The installer
    // begins after a pause so this process is gone and its files are free.
    QProcess p;
    p.setProgram(QStringLiteral("cmd.exe"));
    p.setNativeArguments(QStringLiteral("/d /s /c \"ping -n 3 127.0.0.1 >nul & \"%1\" /passive /norestart INSTALLFOLDER=\"%2\" DESKTOP_SHORTCUT=%3 & start \"\" \"%2\\andub.exe\"\"")
                             .arg(QDir::toNativeSeparators(file_), dir, desktop ? QStringLiteral("1") : QStringLiteral("0")));
    p.setWorkingDirectory(QDir::tempPath()); // not the folder being replaced
    p.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* a) { a->flags |= 0x08000000; /* CREATE_NO_WINDOW */ });
    if (!p.startDetached()) {
        set(QStringLiteral("failed"), QStringLiteral("Не вдалося запустити інсталятор"));
        return;
    }
    QCoreApplication::quit();
}

void Updater::openPage() const {
    const QString page = QString::fromStdString(info_.page);
    QDesktopServices::openUrl(QUrl(page.startsWith(QLatin1String("https://github.com/navik677/andub/"))
                                       ? page : QStringLiteral("https://github.com/navik677/andub/releases")));
}

} // namespace anime::app
