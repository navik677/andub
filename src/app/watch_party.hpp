#pragma once

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include "../models/anime.hpp"

class QQmlEngine;
class QJSEngine;
class QNetworkAccessManager;
class QNetworkReply;
class QLocalServer;

namespace anime::app {

class Details;
class PlayerSession;

// Watching together through a link. Everyone in a room runs their own copy of
// the video; the room only passes along what is playing: title, episode,
// position, pause. Anyone may pause, seek or switch episodes, and the others
// follow. Messages go through the public ntfy.sh relay, sealed with the key
// from the link (see utils/party_crypto.hpp).
class WatchParty : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    Q_PROPERTY(QString link READ link NOTIFY activeChanged)
    Q_PROPERTY(QString code READ code NOTIFY activeChanged)
    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
    // Other people in the room right now
    Q_PROPERTY(int others READ others NOTIFY othersChanged)
    Q_PROPERTY(QStringList names READ names NOTIFY othersChanged)   // theirs; nameless ones are "Глядач"
    // Whose video is loading right now ("Оля, Макс"), "" = nobody's: the others hold on
    Q_PROPERTY(QString waitingFor READ waitingFor NOTIFY waitingForChanged)
    Q_PROPERTY(QStringList reactions READ reactions CONSTANT)
    // Something has played in the room since we joined
    Q_PROPERTY(bool synced READ synced NOTIFY syncedChanged)

public:
    static WatchParty* instance();
    static WatchParty* create(QQmlEngine*, QJSEngine*);

    bool active() const { return !secret_.isEmpty(); }
    QString link() const;
    QString code() const;
    bool connected() const { return connected_; }
    int others() const { return static_cast<int>(peers_.size()); }
    QStringList names() const;
    QString waitingFor() const { return waiting_for_; }
    static QStringList reactions();
    bool synced() const { return synced_; }

    Q_INVOKABLE void createRoom();
    // A link or a bare code; false when there is none in the text
    Q_INVOKABLE bool join(const QString& text);
    Q_INVOKABLE void leave();
    Q_INVOKABLE void copyLink();
    Q_INVOKABLE void say(const QString& text);
    Q_INVOKABLE void react(const QString& emoji);
    // This copy's video has stalled (or is ready again, at `position`)
    Q_INVOKABLE void setWaiting(bool on, double position);
    // What this copy plays now; action: "pause" | "play" | "seek" | "episode" |
    // "speed" when the user did that, "" for a plain reminder. Called on the user's own actions and every few
    // seconds while playing; repeated calls are merged.
    Q_INVOKABLE void share(anime::app::PlayerSession* session, int index, double position, bool paused, double speed,
                           const QString& action);
    // Title page for what the room plays (the last state received)
    Q_INVOKABLE anime::app::Details* openRemote() const;

    // andub:// links: a second copy of the app hands its link to the running
    // one and quits (true), or there is none running (false).
    static bool forwardToRunning(const QString& link);
    void listenForLinks();

signals:
    void activeChanged();
    void connectedChanged();
    void othersChanged();
    void syncedChanged();
    // key, index, position (already moved on by the message's travel time), paused, speed, title,
    // by (name, may be empty), action
    void remoteState(const QVariantMap& state);
    // Someone came in: whoever is in sync and plays something answers with share().
    // Until a copy is in sync it only shares on its user's own actions, so a
    // newcomer never pulls the room over to what it happened to be playing.
    void stateRequested();
    void linkOpened();
    void waitingForChanged();
    // The last one everybody waited for is ready, at this position
    void waitOver(double position);
    void chatReceived(const QString& name, const QString& text, bool own);
    void reactionReceived(const QString& name, const QString& emoji);

private:
    WatchParty();
    void start(const QByteArray& secret, bool own);
    void subscribe();
    void onLine(const QByteArray& line);
    void onMessage(const QJsonObject& m);
    void send(QJsonObject m);
    void sendPendingState();
    void setConnected(bool on);
    void setSynced(bool on);
    struct Peer {
        QString name;
        qint64 heard = 0;         // ms
        qint64 waiting_since = 0; // ms, 0 = its video plays
    };
    void seen(const QString& peer, const QString& name);
    void updateWaiting();
    void notifyFailure(QNetworkReply* reply);
    void prunePeers();

    QByteArray secret_, key_;
    QString topic_;
    QString self_;                       // random id of this copy, per room
    QNetworkAccessManager* net_ = nullptr;
    QPointer<QNetworkReply> stream_;
    QByteArray buffer_;
    int retry_ms_ = 1000;
    bool connected_ = false;
    bool synced_ = false;
    QHash<QString, Peer> peers_;         // by id
    QString waiting_for_;
    bool waiting_ = false;               // this copy asked the room to wait
    qint64 last_reaction_ = 0;
    QTimer ping_, prune_, state_timer_, reconnect_;
    qint64 last_sent_ = 0, last_state_ = 0;
    QJsonObject pending_state_;
    Anime remote_anime_;
    QLocalServer* links_ = nullptr;
};

} // namespace anime::app
