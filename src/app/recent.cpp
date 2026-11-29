#include "recent.hpp"
#include "provider_registry.hpp"
#include <QQmlEngine>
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

Recent::Recent() : entries_(RecentManager::list()) {}

void Recent::reload() {
    entries_ = RecentManager::list();
    emit changed();
}

QVariantList Recent::rows(bool finished) const {
    QVariantList out;
    for (const auto& e : entries_) {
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
        };
    }
    return out;
}

Details* Recent::openDetails(const QString& key) const {
    for (const auto& e : entries_) {
        if (key_of(e.anime) != key) continue;
        auto provider = ProviderRegistry::by_name(e.anime.provider);
        if (!provider) return nullptr;
        auto* d = new Details(e.anime, provider);
        QQmlEngine::setObjectOwnership(d, QQmlEngine::JavaScriptOwnership);
        return d;
    }
    return nullptr;
}

void Recent::remove(const QString& key) {
    for (const auto& e : entries_) {
        if (key_of(e.anime) != key) continue;
        RecentManager::remove(e.anime.provider, e.anime.id);
        reload();
        return;
    }
}

void Recent::touch(RecentEntry entry) {
    RecentManager::touch(std::move(entry));
    reload();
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
