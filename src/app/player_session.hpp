#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include <memory>
#include <set>
#include <vector>
#include "../models/anime.hpp"
#include "../models/episode.hpp"
#include "../models/stream.hpp"
#include "../providers/base_provider.hpp"

namespace anime::app {

// One viewing session in the embedded player: resolves streams for the
// current episode and moves between episodes. The video itself is owned by
// MpvPlayer; the page wires streamReady() into MpvPlayer.load().
class PlayerSession : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by Details.createSession()")

    Q_PROPERTY(QString key READ key CONSTANT)   // Recent.nextFor(key)
    Q_PROPERTY(QString animeTitle READ animeTitle CONSTANT)
    Q_PROPERTY(QString episodeTitle READ episodeTitle NOTIFY indexChanged)
    Q_PROPERTY(int index READ index NOTIFY indexChanged)
    Q_PROPERTY(int count READ count CONSTANT)
    Q_PROPERTY(bool hasPrev READ hasPrev NOTIFY indexChanged)
    Q_PROPERTY(bool hasNext READ hasNext NOTIFY indexChanged)
    Q_PROPERTY(bool resolving READ resolving NOTIFY stateChanged)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)
    Q_PROPERTY(QString quality READ quality NOTIFY stateChanged)
    Q_PROPERTY(QVariantList episodes READ episodes CONSTANT)
    // Labels the current stream offers, best first; quality is the one playing
    Q_PROPERTY(QStringList qualities READ qualities NOTIFY stateChanged)
    // Parts of the current episode the source marked, [{start, end, kind}] in
    // seconds; kind: "opening" | "ending" | "ad"
    Q_PROPERTY(QVariantList segments READ segments NOTIFY indexChanged)

public:
    PlayerSession(Anime anime, std::vector<Episode> episodes, int index,
                  std::shared_ptr<BaseProvider> provider, QObject* parent = nullptr);

    QString key() const { return QString::fromStdString(anime_.provider + ":" + anime_.id); }
    const Anime& anime() const { return anime_; }
    QString animeTitle() const;
    QString episodeTitle() const;
    int index() const { return index_; }
    int count() const { return static_cast<int>(episodes_.size()); }
    bool hasPrev() const { return index_ > 0; }
    bool hasNext() const { return index_ + 1 < count(); }
    bool resolving() const { return resolving_; }
    QString error() const { return error_; }
    QString quality() const { return quality_; }
    QVariantList episodes() const;
    QStringList qualities() const;
    QVariantList segments() const;

    Q_INVOKABLE void start(int index);
    Q_INVOKABLE void next() { if (hasNext()) start(index_ + 1); }
    Q_INVOKABLE void prev() { if (hasPrev()) start(index_ - 1); }
    Q_INVOKABLE void retry() { start(index_); }
    // The player could not open (or lost) the stream at `position`: resolve it
    // again, then try another quality, and only then report an error.
    Q_INVOKABLE void streamFailed(double position);
    // Switches to another quality at `position` and remembers it for later
    // episodes ("" = always the best one)
    Q_INVOKABLE void setQuality(const QString& label, double position);
    // Hands the current stream to an external mpv window, resuming at `position`.
    Q_INVOKABLE void openExternal(double position);
    // Called by the player every few seconds, on episode switch and on close.
    // Near the end (90%) the episode counts as watched and its saved position
    // is dropped; otherwise the position is kept for "Продовжити".
    Q_INVOKABLE void reportPosition(int index, double position, double duration);

signals:
    void indexChanged();
    void stateChanged();
    // start: seconds to resume from (0 = from the beginning)
    void streamReady(const QString& url, const QVariantMap& headers, double start);
    void episodeWatched(int index);
    void progressSaved(int index, double fraction);

private:
    void resolve(double start_at, bool alternative);
    void play(const Quality& q, double start_at);

    static constexpr int MAX_ATTEMPTS = 3;
    int attempt_ = 0;         // automatic retries of the current episode
    double resume_at_ = 0;
    std::string last_url_;
    Anime anime_;
    std::vector<Episode> episodes_;
    std::shared_ptr<BaseProvider> provider_;
    int index_ = 0;
    int request_ = 0;
    bool resolving_ = false;
    QString error_;
    QString quality_;
    Stream stream_;
    std::set<int> watched_;   // marked watched during this session
};

} // namespace anime::app
