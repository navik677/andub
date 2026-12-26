#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include <deque>
#include <optional>
#include "../services/air_schedule.hpp"

class QQmlEngine;
class QJSEngine;

namespace anime::app {

// Countdown to the next episode, for the title page and the viewer's lists.
// Titles are looked up one at a time and remembered until the next launch.
class Schedule : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(int revision READ revision NOTIFY changed) // for bindings on next()

public:
    static Schedule* instance();
    static Schedule* create(QQmlEngine*, QJSEngine*);

    int revision() const { return revision_; }

    // {episode, at (ms since the epoch), date} or {} if unknown. key: "provider:id"
    Q_INVOKABLE QVariantMap next(const QString& key) const;
    // Looks up the titles of the viewer's lists (all but the dropped ones)
    Q_INVOKABLE void loadLists();

    // first: before the others that are waiting
    void request(const Anime& anime, bool first);

signals:
    void changed();

private:
    struct Entry {
        std::optional<NextEpisode> next;
        qint64 stale_at = 0; // unix time to ask again
    };

    Schedule() = default; // private: QML must use create(), not make its own
    void work();

    QHash<QString, Entry> known_;
    std::deque<Anime> queue_;
    bool busy_ = false;
    int revision_ = 0;
};

} // namespace anime::app
