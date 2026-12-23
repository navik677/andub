#include "player_session.hpp"
#include <algorithm>
#include "notifier.hpp"
#include "recent.hpp"
#include "settings.hpp"
#include "../services/history_manager.hpp"
#include "../services/player_service.hpp"
#include <QtConcurrent/QtConcurrentRun>
#include <QFuture>
#include <QThreadPool>
#include <QTimer>

namespace anime::app {

PlayerSession::PlayerSession(Anime anime, std::vector<Episode> episodes, int index,
                             std::shared_ptr<BaseProvider> provider, QObject* parent)
    : QObject(parent), anime_(std::move(anime)), episodes_(std::move(episodes)),
      provider_(std::move(provider)), index_(index) {}

QString PlayerSession::animeTitle() const {
    return QString::fromStdString(anime_.title_ru.empty() ? anime_.title_en : anime_.title_ru);
}

QString PlayerSession::episodeTitle() const {
    if (index_ < 0 || index_ >= count()) return {};
    const Episode& ep = episodes_[static_cast<size_t>(index_)];
    QString s = QStringLiteral("Серія ") + QString::fromStdString(ep.number);
    if (!ep.title.empty() && ep.title != ep.number) s += QStringLiteral(". ") + QString::fromStdString(ep.title);
    return s;
}

QVariantList PlayerSession::episodes() const {
    QVariantList list;
    for (const auto& ep : episodes_) {
        list.append(QVariantMap{
            {"number", QString::fromStdString(ep.number)},
            {"title", ep.title == ep.number ? QString() : QString::fromStdString(ep.title)},
        });
    }
    return list;
}

void PlayerSession::start(int index) {
    if (index < 0 || index >= count()) return;
    const bool changed = index != index_;
    index_ = index;
    resolving_ = true;
    error_.clear();
    quality_.clear();
    stream_ = {};
    if (changed) emit indexChanged();
    emit stateChanged();

    const Episode ep = episodes_[static_cast<size_t>(index)];
    // Resume where this episode was left (watched episodes have no saved position)
    double start_at = 0;
    {
        const auto progress = HistoryManager::get_progress(anime_.provider, anime_.id);
        auto it = progress.find(ep.number);
        if (it != progress.end()) start_at = it->second.position;
    }

    attempt_ = 0;
    last_url_.clear();
    resolve(start_at, false);
}

void PlayerSession::streamFailed(double position) {
    if (resolving_ || !error_.isEmpty()) return;
    if (position > 5) resume_at_ = position;
    if (++attempt_ >= MAX_ATTEMPTS) {
        error_ = QStringLiteral("Потік не відтворюється");
        emit stateChanged();
        return;
    }
    resolving_ = true;
    emit stateChanged();
    const int req = request_;
    QTimer::singleShot(700 * attempt_, this, [this, req] {
        if (req == request_) resolve(resume_at_, attempt_ > 1);
    });
}

void PlayerSession::resolve(double start_at, bool alternative) {
    resume_at_ = start_at;
    const int req = ++request_;
    const Episode ep = episodes_[static_cast<size_t>(index_)];
    QtConcurrent::run([anime = anime_, ep, prov = provider_]() -> Stream {
        try {
            return prov->get_stream(anime, ep);
        } catch (...) {
            return {};
        }
    }).then(this, [this, req, alternative](Stream s) {
        if (req != request_) return; // user already switched episodes
        const Quality* q = alternative ? s.alternative(last_url_) : nullptr;
        if (!q) q = s.preferred(Settings::instance()->quality().toStdString());
        if (!q || q->url.empty()) {
            if (++attempt_ < MAX_ATTEMPTS) { // the site may have hiccuped
                QTimer::singleShot(700 * attempt_, this, [this, req] {
                    if (req == request_) resolve(resume_at_, false);
                });
                return;
            }
            resolving_ = false;
            error_ = QStringLiteral("Не вдалося отримати відео для цієї серії");
            emit stateChanged();
            return;
        }
        resolving_ = false;
        const Quality chosen = *q;
        stream_ = std::move(s);
        play(chosen, resume_at_);
    });
}

void PlayerSession::play(const Quality& q, double start_at) {
    last_url_ = q.url;
    std::string url = q.url;
    if (auto p = url.find(":hls:manifest.m3u8"); p != std::string::npos) url = url.substr(0, p);
    QVariantMap headers;
    for (const auto& [k, v] : q.headers) headers.insert(QString::fromStdString(k), QString::fromStdString(v));
    quality_ = QString::fromStdString(q.label);
    emit stateChanged();
    emit streamReady(QString::fromStdString(url), headers, start_at);
}

void PlayerSession::setQuality(const QString& label, double position) {
    Settings::instance()->setQuality(label);
    if (resolving_) return; // the stream being resolved will use it
    const Quality* q = stream_.preferred(label.toStdString());
    if (!q || q->url.empty() || q->url == last_url_) return;
    const Quality chosen = *q;
    attempt_ = 0;
    resume_at_ = std::max(0.0, position);
    play(chosen, resume_at_);
}

QStringList PlayerSession::qualities() const {
    std::vector<QString> labels;
    for (const auto& q : stream_.qualities) {
        const QString l = QString::fromStdString(q.label);
        if (!q.url.empty() && !l.isEmpty() && std::find(labels.begin(), labels.end(), l) == labels.end()) labels.push_back(l);
    }
    std::stable_sort(labels.begin(), labels.end(), [](const QString& a, const QString& b) {
        return std::atoi(a.toLatin1().constData()) > std::atoi(b.toLatin1().constData());
    });
    return QStringList(labels.begin(), labels.end());
}

QVariantList PlayerSession::segments() const {
    QVariantList out;
    if (index_ < 0 || index_ >= count()) return out;
    const Episode& ep = episodes_[static_cast<size_t>(index_)];
    auto add = [&out](const std::vector<int>& range, const QString& kind) {
        // Unmarked episodes come as 0..0
        if (range.size() != 2 || range[0] < 0 || range[1] - range[0] < 5) return;
        out.append(QVariantMap{{"start", range[0]}, {"end", range[1]}, {"kind", kind}});
    };
    const auto skip = ep.meta.find("skip");
    add(ep.opening_skip, skip != ep.meta.end() && skip->second == "ad" ? QStringLiteral("ad") : QStringLiteral("opening"));
    add(ep.ending_skip, QStringLiteral("ending"));
    return out;
}

void PlayerSession::openExternal(double position) {
    if (index_ < 0 || index_ >= count()) return;
    const Episode ep = episodes_[static_cast<size_t>(index_)];
    const std::string wanted = Settings::instance()->quality().toStdString();
    if (const Quality* q = stream_.preferred(wanted); q && !q->url.empty()) {
        if (!PlayerService::play_external(*q, anime_.title_ru, &ep, position))
            Notifier::post(QStringLiteral("Не вдалося запустити mpv. Перевірте, що його встановлено."), true);
        return;
    }
    QThreadPool::globalInstance()->start([anime = anime_, ep, prov = provider_, position, wanted] {
        try {
            Stream s = prov->get_stream(anime, ep);
            if (const Quality* q = s.preferred(wanted); q && !q->url.empty()) {
                if (!PlayerService::play_external(*q, anime.title_ru, &ep, position))
                    Notifier::post(QStringLiteral("Не вдалося запустити mpv. Перевірте, що його встановлено."), true);
                return;
            }
        } catch (...) {}
        Notifier::post(QStringLiteral("Не вдалося отримати відео для цієї серії"), true);
    });
}

void PlayerSession::reportPosition(int index, double position, double duration) {
    if (index < 0 || index >= count() || position <= 0) return;
    // A stream that really plays earns its automatic retries back
    if (index == index_ && position > resume_at_ + 10) attempt_ = 0;
    const Episode& ep = episodes_[static_cast<size_t>(index)];
    const bool near_end = duration > 0 && position >= duration * 0.9;
    if (near_end) {
        if (watched_.insert(index).second) {
            HistoryManager::mark_watched(anime_.provider, anime_.id, ep.number);
            HistoryManager::clear_progress(anime_.provider, anime_.id, ep.number);
            RecentEntry r;
            r.anime = anime_;
            r.total = count();
            r.finished = index + 1 >= count();
            r.episode = episodes_[static_cast<size_t>(r.finished ? index : index + 1)].number;
            Recent::instance()->touch(std::move(r));
            emit episodeWatched(index);
        }
        return;
    }
    // The first seconds are the opening logo: not worth resuming from
    if (position < 20) return;
    // Keep a few seconds of context when resuming
    HistoryManager::save_progress(anime_.provider, anime_.id, ep.number, std::max(0.0, position - 3), duration);
    RecentEntry r;
    r.anime = anime_;
    r.total = count();
    r.episode = ep.number;
    r.position = std::max(0.0, position - 3);
    r.duration = duration;
    Recent::instance()->touch(std::move(r));
    emit progressSaved(index, duration > 0 ? position / duration : 0);
}

} // namespace anime::app
