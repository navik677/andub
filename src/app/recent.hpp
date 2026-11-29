#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <set>
#include <vector>
#include "details.hpp"
#include "../services/recent_manager.hpp"

class QQmlEngine;
class QJSEngine;

namespace anime::app {

// Titles the viewer has watched, for the rows on the catalog's front page.
class Recent : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // [{key, title, poster, episode, position, fraction, providerName, total, next}]
    // next: a season to start after a finished one; its key starts with "next:"
    Q_PROPERTY(QVariantList continueWatching READ continueWatching NOTIFY changed)
    Q_PROPERTY(QVariantList watched READ watched NOTIFY changed)
    Q_PROPERTY(int revision READ revision NOTIFY changed)   // for bindings on nextFor()

public:
    static Recent* instance();
    static Recent* create(QQmlEngine*, QJSEngine*);

    QVariantList continueWatching() const { return rows(false); }
    QVariantList watched() const { return rows(true); }

    int revision() const { return revision_; }
    // {key, title, poster} of the season after a finished title, {} if none
    Q_INVOKABLE QVariantMap nextFor(const QString& key) const;

    Q_INVOKABLE anime::app::Details* openDetails(const QString& key) const;
    // Takes the title off the rows; watched marks and positions stay
    Q_INVOKABLE void remove(const QString& key);

    void touch(RecentEntry entry);
    bool contains(const Anime& a) const;
    void forget(const Anime& a);

signals:
    void changed();

private:
    Recent();
    QVariantList rows(bool finished) const;
    void reload();
    void lookUpNext(const Anime& a);
    void recheck();
    bool has(const Anime& a) const { return contains(a); }
    std::set<QString> looking_;
    int revision_ = 0;
    std::vector<RecentEntry> entries_;
};

} // namespace anime::app
