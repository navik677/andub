#include "library.hpp"

#include <QDateTime>
#include <QFuture>
#include <QGuiApplication>
#include <QQmlEngine>
#include <QVariantMap>
#include <QtConcurrent/QtConcurrentRun>
#include <set>

#include "catalog.hpp"
#include "notifier.hpp"
#include "provider_registry.hpp"
#include "settings.hpp"
#include "system_notice.hpp"

namespace anime::app {

static constexpr int FIRST_CHECK_MS = 12000;           // the catalog loads first
static constexpr int CHECK_EVERY_MS = 60 * 60 * 1000;
static constexpr int RECHECK_AFTER_S = 3 * 3600;       // per title
static constexpr int GAP_MS = 1200;                    // between requests: not a burst at one site

static QString key_of(const Anime& a) { return QString::fromStdString(a.provider + ":" + a.id); }

Library* Library::instance() {
    static auto* l = new Library();
    return l;
}

Library* Library::create(QQmlEngine*, QJSEngine*) {
    QQmlEngine::setObjectOwnership(instance(), QQmlEngine::CppOwnership);
    return instance();
}

Library::Library() {
    reload();
    connect(SystemNotice::instance(), &SystemNotice::clicked, this, &Library::opened);
    QTimer::singleShot(FIRST_CHECK_MS, this, [this] { check(false); });
    hourly_.setInterval(CHECK_EVERY_MS);
    connect(&hourly_, &QTimer::timeout, this, [this] { check(false); });
    hourly_.start();
}

QString Library::label(const QString& list) {
    if (list == QLatin1String("watching")) return QStringLiteral("Дивлюся");
    if (list == QLatin1String("planned")) return QStringLiteral("Заплановано");
    if (list == QLatin1String("dropped")) return QStringLiteral("Кинув");
    if (list == QLatin1String("favorite")) return QStringLiteral("Улюблені");
    return {};
}

QVariantList Library::lists() const {
    QVariantList out;
    for (const char* id : {"favorite", "watching", "planned", "dropped"}) {
        int n = 0;
        for (const auto& t : titles_) n += t.list == id;
        const QString value = QString::fromLatin1(id);
        out << QVariantMap{{"label", label(value)}, {"value", value}, {"count", n}};
    }
    return out;
}

void Library::reload() {
    titles_ = FavoritesManager::entries();
    fresh_.clear();
    for (const auto& t : titles_) {
        if (t.fresh() > 0) fresh_.insert(key_of(t.anime), t.fresh());
    }
    ++revision_;
    emit changed();
}

void Library::setList(const Anime& anime, const QString& list, int episodes) {
    FavoritesManager::set_list(anime, list.toStdString());
    FavoritesManager::mark_seen(anime.provider, anime.id, episodes);
    reload();
    Catalog::instance()->favoritesEdited();
}

void Library::seen(const Anime& anime, int episodes) {
    if (FavoritesManager::mark_seen(anime.provider, anime.id, episodes)) reload();
}

int Library::countEpisodes(const std::vector<Episode>& episodes) {
    std::set<std::string> numbers;
    for (const auto& e : episodes) numbers.insert(e.number);
    return static_cast<int>(numbers.size());
}

void Library::checkNow() { check(true); }

void Library::check(bool force) {
    if (checking_ || (!force && !Settings::instance()->episodeNews())) return;
    const auto due = QDateTime::currentSecsSinceEpoch() - RECHECK_AFTER_S;
    queue_.clear();
    for (const auto& t : titles_) {
        if (t.list != "favorite" && t.list != "watching") continue;
        if (!force && t.checked > due) continue;
        // Nothing more comes out for a finished title once it has been counted
        if (t.anime.airing == Airing::Finished && t.latest > 0) continue;
        queue_.push_back(t.anime);
    }
    if (queue_.empty()) return;
    checking_ = true;
    checkNext();
}

void Library::checkNext() {
    if (queue_.empty()) {
        checking_ = false;
        announce();
        return;
    }
    const Anime a = queue_.back();
    queue_.pop_back();
    auto provider = ProviderRegistry::by_name(a.provider);
    QtConcurrent::run([a, provider]() -> int {
        try {
            return countEpisodes(provider->get_episodes(a));
        } catch (...) {
            return 0;
        }
    }).then(this, [this, a](int count) {
        const int added = FavoritesManager::record_count(a.provider, a.id, count);
        if (count > 0) reload();
        if (added > 0) {
            const QString title = QString::fromStdString(a.title_ru.empty() ? a.title_en : a.title_ru);
            news_ << (added == 1 ? title : title + QStringLiteral(" (+%1)").arg(added));
        }
        QTimer::singleShot(GAP_MS, this, &Library::checkNext);
    });
}

void Library::announce() {
    if (news_.isEmpty()) return;
    const QStringList news = std::exchange(news_, {});
    QString text = news.mid(0, 3).join(QStringLiteral(", "));
    if (news.size() > 3) text += QStringLiteral(" та ще %1").arg(news.size() - 3);
    const QString head = news.size() == 1 ? QStringLiteral("Вийшла нова серія") : QStringLiteral("Вийшли нові серії");
    // In front of the viewer a line inside the window is enough
    if (QGuiApplication::applicationState() == Qt::ApplicationActive) Notifier::post(head + QStringLiteral(": ") + text);
    else SystemNotice::instance()->show(head, text);
}

} // namespace anime::app
