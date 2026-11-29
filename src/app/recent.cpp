#include "recent.hpp"
#include "provider_registry.hpp"
#include "../services/next_season.hpp"
#include <QDateTime>
#include <QQmlEngine>
#include <QTimer>
#include <QtConcurrent/QtConcurrentRun>
#include <QFuture>
#include <QVariantMap>

namespace anime::app {

static QString key_of(const Anime& a) {
    return QString::fromStdString(a.provider + ":" + a.id);
}

Recent* Recent::instance() {
    static auto* r = new Recent();
    return r;
}

Recent* Recent::create(QQmlEngine*, QJSEngine*) {
    QQmlEngine::setObjectOwnership(instance(), QQmlEngine::CppOwnership);
    return instance();
}

Recent::Recent() : entries_(RecentManager::list()) {
    // A season may come out after the previous one was finished
    QTimer::singleShot(9000, this, &Recent::recheck);
}

void Recent::recheck() {
    const auto day_ago = QDateTime::currentSecsSinceEpoch() - 24 * 3600;
    int left = 4; // a few sites a day, not the whole history at once
    for (const auto& e : entries_) {
        if (!e.finished || !e.next.id.empty() || e.next_dismissed || e.next_checked > day_ago) continue;
        lookUpNext(e.anime);
        if (--left == 0) break;
    }
}

void Recent::lookUpNext(const Anime& a) {
    const QString key = key_of(a);
    auto provider = ProviderRegistry::by_name(a.provider);
    if (!provider || !looking_.insert(key).second) return;
    QtConcurrent::run([a, provider]() -> Anime { return find_next_season(*provider, a); })
        .then(this, [this, a, key](Anime next) {
            looking_.erase(key);
            RecentManager::set_next(a.provider, a.id, next);
            reload();
        });
}

QVariantMap Recent::nextFor(const QString& key) const {
    for (const auto& e : entries_) {
        if (key_of(e.anime) != key || !e.finished || e.next.id.empty()) continue;
        return {{"key", QStringLiteral("next:") + key},
                {"title", QString::fromStdString(e.next.title_ru.empty() ? e.next.title_en : e.next.title_ru)},
                {"poster", QString::fromStdString(e.next.poster_url)}};
    }
    return {};
}

void Recent::reload() {
    entries_ = RecentManager::list();
    ++revision_;
    emit changed();
}

QVariantList Recent::rows(bool finished) const {
    QVariantList out;
    for (const auto& e : entries_) {
        // After a finished season the next one belongs to "continue", until it is started
        if (!finished && e.finished && !e.next.id.empty() && !e.next_dismissed && !has(e.next)) {
            out << QVariantMap{
                {"key", QStringLiteral("next:") + key_of(e.anime)},
                {"title", QString::fromStdString(e.next.title_ru.empty() ? e.next.title_en : e.next.title_ru)},
                {"poster", QString::fromStdString(e.next.poster_url)},
                {"episode", QString()},
                {"position", 0.0},
                {"fraction", 0.0},
                {"providerName", QString::fromStdString(ProviderRegistry::display_name(e.next.provider))},
                {"total", 0},
                {"next", true},
            };
        }
        if (e.finished != finished) continue;
        out << QVariantMap{
            {"key", key_of(e.anime)},
            {"title", QString::fromStdString(e.anime.title_ru.empty() ? e.anime.title_en : e.anime.title_ru)},
            {"poster", QString::fromStdString(e.anime.poster_url)},
            {"episode", QString::fromStdString(e.episode)},
            {"position", e.position},
            {"fraction", e.duration > 0 ? e.position / e.duration : 0.0},
            {"providerName", QString::fromStdString(ProviderRegistry::display_name(e.anime.provider))},
            {"total", e.total},
            {"next", false},
        };
    }
    return out;
}

Details* Recent::openDetails(const QString& key) const {
    const bool next = key.startsWith(QLatin1String("next:"));
    const QString own = next ? key.mid(5) : key;
    for (const auto& e : entries_) {
        if (key_of(e.anime) != own) continue;
        const Anime& a = next ? e.next : e.anime;
        auto provider = ProviderRegistry::by_name(a.provider);
        if (!provider || a.id.empty()) return nullptr;
        auto* d = new Details(a, provider);
        QQmlEngine::setObjectOwnership(d, QQmlEngine::JavaScriptOwnership);
        return d;
    }
    return nullptr;
}

void Recent::remove(const QString& key) {
    const bool next = key.startsWith(QLatin1String("next:"));
    const QString own = next ? key.mid(5) : key;
    for (const auto& e : entries_) {
        if (key_of(e.anime) != own) continue;
        if (next) RecentManager::dismiss_next(e.anime.provider, e.anime.id);
        else RecentManager::remove(e.anime.provider, e.anime.id);
        reload();
        return;
    }
}

void Recent::touch(RecentEntry entry) {
    const bool finished = entry.finished;
    const Anime a = entry.anime;
    RecentManager::touch(std::move(entry));
    reload();
    if (finished && nextFor(key_of(a)).isEmpty()) lookUpNext(a);
}

bool Recent::contains(const Anime& a) const {
    for (const auto& e : entries_) {
        if (e.anime.provider == a.provider && e.anime.id == a.id) return true;
    }
    return false;
}

void Recent::forget(const Anime& a) {
    RecentManager::remove(a.provider, a.id);
    reload();
}

} // namespace anime::app
