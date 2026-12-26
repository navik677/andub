#include "schedule.hpp"

#include <QDateTime>
#include <QFuture>
#include <QLocale>
#include <QQmlEngine>
#include <QTimer>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>

#include "../services/favorites_manager.hpp"

namespace anime::app {

static constexpr int GAP_MS = 2200;                // AniList allows 30 requests a minute
static constexpr qint64 ASK_AGAIN_S = 6 * 3600;
static constexpr qint64 RETRY_S = 5 * 60;          // after a failed request
static constexpr qint64 AFTER_AIRING_S = 30 * 60;  // "вже вийшла" is shown for at least this long

static QString key_of(const Anime& a) { return QString::fromStdString(a.provider + ":" + a.id); }

Schedule* Schedule::instance() {
    static auto* s = new Schedule();
    return s;
}

Schedule* Schedule::create(QQmlEngine*, QJSEngine*) {
    QQmlEngine::setObjectOwnership(instance(), QQmlEngine::CppOwnership);
    return instance();
}

QVariantMap Schedule::next(const QString& key) const {
    const auto it = known_.constFind(key);
    if (it == known_.cend() || !it->next) return {};
    const auto at = QDateTime::fromSecsSinceEpoch(it->next->airs_at);
    return {{"episode", it->next->episode},
            {"at", static_cast<double>(it->next->airs_at) * 1000},
            {"date", QLocale(QLocale::Ukrainian).toString(at, QStringLiteral("dddd, d MMMM, HH:mm"))}};
}

void Schedule::loadLists() {
    for (const auto& t : FavoritesManager::entries()) {
        if (t.list != "dropped") request(t.anime, false);
    }
}

void Schedule::request(const Anime& anime, bool first) {
    if (anime.airing == Airing::Finished || anime.kind == Kind::Movie) return;
    const QString key = key_of(anime);
    const auto it = known_.constFind(key);
    if (it != known_.cend() && QDateTime::currentSecsSinceEpoch() < it->stale_at) return;
    const auto queued = std::find_if(queue_.begin(), queue_.end(), [&](const Anime& a) { return key_of(a) == key; });
    if (queued != queue_.end()) {
        if (!first) return;
        queue_.erase(queued);
    }
    if (first) queue_.push_front(anime);
    else queue_.push_back(anime);
    work();
}

void Schedule::work() {
    if (busy_ || queue_.empty()) return;
    busy_ = true;
    const Anime a = queue_.front();
    queue_.pop_front();
    QtConcurrent::run([a] { return find_next_episode(a); }).then(this, [this, key = key_of(a)](AirLookup found) {
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        Entry& e = known_[key];
        if (found.ok) {
            e.next = found.next;
            e.stale_at = now + ASK_AGAIN_S;
            if (e.next) e.stale_at = std::min<qint64>(e.stale_at, std::max<qint64>(now, e.next->airs_at) + AFTER_AIRING_S);
        } else {
            e.stale_at = now + RETRY_S;
        }
        ++revision_;
        emit changed();
        QTimer::singleShot(GAP_MS, this, [this] {
            busy_ = false;
            work();
        });
    });
}

} // namespace anime::app
