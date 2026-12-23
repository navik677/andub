#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

namespace anime::app {

// Persistent user preferences, stored in settings.json next to favorites/history.
class Settings : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)
    Q_PROPERTY(QString accent READ accent WRITE setAccent NOTIFY accentChanged)
    Q_PROPERTY(bool externalPlayer READ externalPlayer WRITE setExternalPlayer NOTIFY externalPlayerChanged)
    Q_PROPERTY(QString upscaler READ upscaler WRITE setUpscaler NOTIFY upscalerChanged)
    Q_PROPERTY(QVariantList upscalerProfiles READ upscalerProfiles CONSTANT)
    Q_PROPERTY(bool shadersAvailable READ shadersAvailable CONSTANT)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
    // Video quality to start with ("1080p"...); empty = the best available
    Q_PROPERTY(QString quality READ quality WRITE setQuality NOTIFY qualityChanged)
    // Jump over openings and endings the source has marked, without asking
    Q_PROPERTY(bool autoSkip READ autoSkip WRITE setAutoSkip NOTIFY autoSkipChanged)
    // Look out for new episodes of the listed titles
    Q_PROPERTY(bool episodeNews READ episodeNews WRITE setEpisodeNews NOTIFY episodeNewsChanged)
    // How the others in a watch-together room see this viewer; may be empty
    Q_PROPERTY(QString partyName READ partyName WRITE setPartyName NOTIFY partyNameChanged)
    Q_PROPERTY(QString downloadsPath READ downloadsPath CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)

public:
    static Settings* instance();
    static Settings* create(QQmlEngine*, QJSEngine*);

    QString theme() const { return theme_; }
    void setTheme(const QString& v);
    QString accent() const { return accent_; }
    void setAccent(const QString& v);
    bool externalPlayer() const { return external_; }
    void setExternalPlayer(bool v);
    QString upscaler() const { return upscaler_; }
    void setUpscaler(const QString& v);
    QVariantList upscalerProfiles() const;
    bool shadersAvailable() const;
    double volume() const { return volume_; }
    void setVolume(double v);
    QString quality() const { return quality_; }
    void setQuality(const QString& v);
    bool autoSkip() const { return auto_skip_; }
    void setAutoSkip(bool v);
    bool episodeNews() const { return episode_news_; }
    void setEpisodeNews(bool v);
    QString partyName() const { return party_name_; }
    void setPartyName(const QString& v);
    QString downloadsPath() const;
    QString version() const;

    QString provider() const;
    void setProvider(const QString& name);

    Q_INVOKABLE QString upscalerName(const QString& id) const;
    Q_INVOKABLE void openFolder(const QString& path) const;

signals:
    void themeChanged();
    void accentChanged();
    void externalPlayerChanged();
    void upscalerChanged();
    void volumeChanged();
    void qualityChanged();
    void autoSkipChanged();
    void partyNameChanged();
    void episodeNewsChanged();

private:
    Settings();
    QString theme_;
    QString accent_;
    bool external_ = false;
    QString upscaler_;
    double volume_ = 100.0;
    QString quality_;
    bool auto_skip_ = false;
    QString party_name_;
    bool episode_news_ = true;
};

} // namespace anime::app
