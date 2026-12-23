#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <vector>
#include "../services/favorites_manager.hpp"

class QQmlEngine;
class QJSEngine;

namespace anime::app {

// The viewer's lists (favorites, watching, planned, dropped) and the look-out
// for new episodes of the titles in the first two.
class Library : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QVariantList lists READ lists NOTIFY changed)     // [{label, value, count, icon}]
    Q_PROPERTY(int total READ total NOTIFY changed)
    Q_PROPERTY(int freshTitles READ freshTitles NOTIFY changed)  // titles with unseen new episodes
    Q_PROPERTY(int revision READ revision NOTIFY changed)        // for bindings on fresh()

public:
    static Library* instance();
    static Library* create(QQmlEngine*, QJSEngine*);

    QVariantList lists() const;
    int total() const { return static_cast<int>(titles_.size()); }
    int freshTitles() const { return static_cast<int>(fresh_.size()); }
    int revision() const { return revision_; }

    // New episodes since the viewer last opened the title ("provider:id")
    Q_INVOKABLE int fresh(const QString& key) const { return fresh_.value(key); }
    Q_INVOKABLE static QString label(const QString& list);
    Q_INVOKABLE void checkNow();

    void setList(const Anime& anime, const QString& list, int episodes);
    void seen(const Anime& anime, int episodes);
    // Dubs of one episode are separate entries on some sites
    static int countEpisodes(const std::vector<Episode>& episodes);

signals:
    void changed();
    // The viewer clicked the Windows notification
    void opened();

private:
    Library();
    void reload();
    void check(bool force);
    void checkNext();
    void announce();

    std::vector<SavedTitle> titles_;
    QHash<QString, int> fresh_;
    int revision_ = 0;
    QTimer hourly_;
    std::vector<Anime> queue_;
    bool checking_ = false;
    QStringList news_;
};

} // namespace anime::app
