#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <memory>
#include "episode_list_model.hpp"
#include "player_session.hpp"
#include "../models/anime.hpp"
#include "../providers/base_provider.hpp"

namespace anime::app {

// State behind the title page: metadata, episode list, watch progress, favorite flag.
class Details : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by Catalog.openDetails()")

    Q_PROPERTY(QString key READ key CONSTANT)   // Recent.nextFor(key)
    Q_PROPERTY(QString title READ title NOTIFY infoChanged)
    Q_PROPERTY(QString titleEn READ titleEn NOTIFY infoChanged)
    Q_PROPERTY(QString description READ description NOTIFY infoChanged)
    Q_PROPERTY(int year READ year NOTIFY infoChanged)
    Q_PROPERTY(QString status READ status NOTIFY infoChanged)
    Q_PROPERTY(QString ageRating READ ageRating NOTIFY infoChanged)
    Q_PROPERTY(QString rating READ rating NOTIFY infoChanged)
    Q_PROPERTY(QStringList genres READ genres NOTIFY infoChanged)
    Q_PROPERTY(QString poster READ poster NOTIFY infoChanged)
    Q_PROPERTY(QString providerName READ providerName CONSTANT)
    // The viewer's list this title is in ("" = none), see Library
    Q_PROPERTY(QString savedList READ savedList WRITE setSavedList NOTIFY savedListChanged)
    Q_PROPERTY(anime::app::EpisodeListModel* episodes READ episodes CONSTANT)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(int watchedCount READ watchedCount NOTIFY progressChanged)
    Q_PROPERTY(int resumeIndex READ resumeIndex NOTIFY progressChanged)
    Q_PROPERTY(QString resumeNumber READ resumeNumber NOTIFY progressChanged)
    // Seconds into the resume episode (0 = start it from the beginning)
    Q_PROPERTY(double resumePosition READ resumePosition NOTIFY progressChanged)
    // Anything to continue: a watched episode or a saved position
    Q_PROPERTY(bool hasProgress READ hasProgress NOTIFY progressChanged)

    // The same title at other sources (other dubs), filled by findElsewhere():
    // [{providerName, title}]
    Q_PROPERTY(QVariantList elsewhere READ elsewhere NOTIFY elsewhereChanged)
    Q_PROPERTY(bool searchingElsewhere READ searchingElsewhere NOTIFY elsewhereChanged)

public:
    Details(Anime anime, std::shared_ptr<BaseProvider> provider, QObject* parent = nullptr);

    QString key() const { return QString::fromStdString(anime_.provider + ":" + anime_.id); }
    QString title() const;
    QString titleEn() const;
    QString description() const { return QString::fromStdString(anime_.description); }
    int year() const { return anime_.year; }
    QString status() const { return QString::fromStdString(anime_.status); }
    QString ageRating() const { return QString::fromStdString(anime_.age_rating); }
    QString rating() const;
    QStringList genres() const;
    QString poster() const { return QString::fromStdString(anime_.poster_url); }
    QString providerName() const;
    QString savedList() const { return saved_list_; }
    void setSavedList(const QString& list);
    EpisodeListModel* episodes() { return &episodes_; }
    bool loading() const { return loading_; }
    int watchedCount() const { return episodes_.watchedCount(); }
    int resumeIndex() const;
    QString resumeNumber() const;
    double resumePosition() const;
    bool hasProgress() const { return watchedCount() > 0 || episodes_.lastInProgress() >= 0; }

    QVariantList elsewhere() const;
    bool searchingElsewhere() const { return sources_left_ > 0; }

    Q_INVOKABLE void reload();
    Q_INVOKABLE void findElsewhere();
    // Its page, with what was watched here carried over
    Q_INVOKABLE anime::app::Details* openElsewhere(int index) const;
    Q_INVOKABLE anime::app::PlayerSession* createSession(int index);
    Q_INVOKABLE void playExternal(int index);
    Q_INVOKABLE void download(int index);
    // Forget watched marks and saved positions of this title ("Переглянути знову")
    Q_INVOKABLE void resetProgress();

signals:
    void infoChanged();
    void savedListChanged();
    void loadingChanged();
    void elsewhereChanged();
    void progressChanged();

private:
    void markWatched(int index);
    void rememberTitle();
    void progressSaved(int index, double fraction);

    Anime anime_;
    std::shared_ptr<BaseProvider> provider_;
    EpisodeListModel episodes_;
    QString saved_list_;
    bool loading_ = false;
    int reload_attempts_ = 0;
    std::vector<Anime> elsewhere_;
    int sources_left_ = 0;
    bool searched_ = false;
    Anime carry_from_;       // take its history once the episodes are known
};

} // namespace anime::app
