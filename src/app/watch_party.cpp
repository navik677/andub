#include "watch_party.hpp"

#include <QClipboard>
#include <QCryptographicHash>
#include <QDateTime>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QLocalServer>
#include <QLocalSocket>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QQmlEngine>
#include <QUuid>
#include <algorithm>

#include "details.hpp"
#include "notifier.hpp"
#include "player_session.hpp"
#include "provider_registry.hpp"
#include "settings.hpp"
#include "../models/anime_json.hpp"
#include "../utils/json.hpp"
#include "../utils/party_crypto.hpp"

namespace anime::app {

static constexpr auto RELAY = "https://ntfy.sh/";
static constexpr auto PAGE = "https://navik677.github.io/andub/watch/#";
static constexpr int PING_MS = 20000;     // "still here", when nothing else was sent
static constexpr int GONE_MS = 50000;     // not heard for this long: left
static constexpr int STATE_GAP_MS = 500;  // seeks in a row go out as one message
static constexpr int WAIT_MS = 30000;     // nobody is waited for longer than this
static constexpr int REACTION_GAP_MS = 1500; // the relay allows about 60 messages in a burst
static constexpr int MAX_CHAT = 300;
static constexpr int MAX_BODY = 4000;     // ntfy turns longer messages into attachments

static qint64 now_ms() { return QDateTime::currentMSecsSinceEpoch(); }

// Names and chat come from other people: plain, short, on one line
static QString clean(const QString& text, int limit) {
    QString s = text.simplified();
    s.removeIf([](QChar c) { return c.category() == QChar::Other_Control || c.category() == QChar::Other_Format; });
    return s.left(limit);
}

static QString shown_name(const QString& name) { return name.isEmpty() ? QStringLiteral("Глядач") : name; }

static QString links_server_name() {
    // Per Windows user: pipe names are shared by everyone on the machine
    const QByteArray user = qgetenv("USERNAME");
    return QStringLiteral("andub-links-") +
           QString::fromLatin1(QCryptographicHash::hash(user, QCryptographicHash::Sha256).toHex().left(12));
}

WatchParty* WatchParty::instance() {
    static auto* p = new WatchParty();
    return p;
}

WatchParty* WatchParty::create(QQmlEngine*, QJSEngine*) {
    QQmlEngine::setObjectOwnership(instance(), QQmlEngine::CppOwnership);
    return instance();
}

WatchParty::WatchParty() : net_(new QNetworkAccessManager(this)) {
    ping_.setInterval(PING_MS / 2);
    connect(&ping_, &QTimer::timeout, this, [this] {
        if (connected_ && now_ms() - last_sent_ >= PING_MS) send({{"type", "ping"}});
    });
    prune_.setInterval(5000);
    connect(&prune_, &QTimer::timeout, this, &WatchParty::prunePeers);
    state_timer_.setSingleShot(true);
    connect(&state_timer_, &QTimer::timeout, this, &WatchParty::sendPendingState);
    reconnect_.setSingleShot(true);
    connect(&reconnect_, &QTimer::timeout, this, &WatchParty::subscribe);
}

QString WatchParty::code() const { return active() ? party::code_of(secret_) : QString(); }

QString WatchParty::link() const { return active() ? QString::fromLatin1(PAGE) + code() : QString(); }

void WatchParty::createRoom() {
    start(party::new_secret(), true);
    Notifier::post(QStringLiteral("Кімнату створено. Скопіюйте посилання й надішліть його друзям"));
}

bool WatchParty::join(const QString& text) {
    const QByteArray secret = party::secret_from_text(text);
    if (secret.isEmpty()) return false;
    if (secret != secret_) {
        start(secret, false);
        Notifier::post(QStringLiteral("Ви приєдналися до спільного перегляду"));
    }
    return true;
}

void WatchParty::start(const QByteArray& secret, bool own) {
    if (active()) leave();
    secret_ = secret;
    key_ = party::key_of(secret);
    topic_ = party::topic_of(secret);
    self_ = QUuid::createUuid().toString(QUuid::Id128).left(12);
    retry_ms_ = 1000;
    remote_anime_ = Anime{};
    setSynced(own); // a new room starts from what plays here; a joined one from the room
    emit activeChanged();
    ping_.start();
    prune_.start();
    subscribe();
}

void WatchParty::leave() {
    if (!active()) return;
    if (connected_) send({{"type", "bye"}});
    reconnect_.stop();
    ping_.stop();
    prune_.stop();
    state_timer_.stop();
    pending_state_ = {};
    if (stream_) {
        stream_->disconnect(this);
        stream_->abort();
        stream_->deleteLater();
    }
    secret_.clear();
    key_.clear();
    topic_.clear();
    buffer_.clear();
    const bool had_peers = !peers_.isEmpty();
    peers_.clear();
    waiting_ = false;
    updateWaiting();
    setConnected(false);
    setSynced(false);
    emit activeChanged();
    if (had_peers) emit othersChanged();
}

void WatchParty::copyLink() {
    if (!active()) return;
    QGuiApplication::clipboard()->setText(link());
    Notifier::post(QStringLiteral("Посилання скопійовано"));
}

void WatchParty::subscribe() {
    if (!active()) return;
    QNetworkRequest req(QUrl(QString::fromLatin1(RELAY) + topic_ + QStringLiteral("/json")));
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Andub/") + QCoreApplication::applicationVersion());
    // The relay sends a keepalive every 45 s: silence longer than that is a dead connection
    req.setTransferTimeout(70000);
    buffer_.clear();
    auto* reply = net_->get(req);
    stream_ = reply;
    connect(reply, &QNetworkReply::readyRead, this, [this, reply] {
        buffer_ += reply->readAll();
        for (qsizetype nl; (nl = buffer_.indexOf('\n')) >= 0;) {
            const QByteArray line = buffer_.left(nl);
            buffer_.remove(0, nl + 1);
            onLine(line);
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply != stream_) return;
        setConnected(false);
        if (!active()) return;
        reconnect_.start(retry_ms_);
        retry_ms_ = std::min(retry_ms_ * 2, 30000);
    });
}

void WatchParty::onLine(const QByteArray& line) {
    const QJsonObject ev = QJsonDocument::fromJson(line).object();
    const QString kind = ev.value(QStringLiteral("event")).toString();
    if (kind == QLatin1String("open")) {
        retry_ms_ = 1000;
        setConnected(true);
        send({{"type", "hello"}});
        return;
    }
    if (kind != QLatin1String("message")) return;
    const QByteArray sealed = QByteArray::fromBase64(ev.value(QStringLiteral("message")).toString().toLatin1());
    const auto plain = party::open(key_, sealed);
    if (!plain) return; // not ours, or altered on the way
    const QJsonObject m = QJsonDocument::fromJson(*plain).object();
    const QString from = m.value(QStringLiteral("from")).toString();
    if (from.isEmpty() || from == self_) return;
    onMessage(m);
}

void WatchParty::onMessage(const QJsonObject& m) {
    const QString from = m.value(QStringLiteral("from")).toString();
    const QString type = m.value(QStringLiteral("type")).toString();
    if (type == QLatin1String("bye")) {
        if (peers_.contains(from)) {
            const QString name = shown_name(peers_.take(from).name);
            emit othersChanged();
            updateWaiting();
            Notifier::post(name + QStringLiteral(": вихід з кімнати"));
        }
        return;
    }
    seen(from, clean(m.value(QStringLiteral("name")).toString(), 24));
    const QString name = peers_[from].name;
    if (type == QLatin1String("hello")) {
        Notifier::post(shown_name(name) + QStringLiteral(": тепер у кімнаті"));
        send({{"type", waiting_ ? "wait" : "ping"}, {"on", waiting_}}); // so that they know who is here
        emit stateRequested();
        return;
    }
    if (type == QLatin1String("chat")) {
        const QString text = clean(m.value(QStringLiteral("text")).toString(), MAX_CHAT);
        if (!text.isEmpty()) emit chatReceived(shown_name(name), text, false);
        return;
    }
    if (type == QLatin1String("react")) {
        const QString emoji = m.value(QStringLiteral("emoji")).toString();
        if (reactions().contains(emoji)) emit reactionReceived(shown_name(name), emoji);
        return;
    }
    if (type == QLatin1String("wait")) {
        const bool on = m.value(QStringLiteral("on")).toBool();
        const bool was = peers_[from].waiting_since > 0;
        peers_[from].waiting_since = on ? now_ms() : 0;
        // Position first: the others line up with it before they go on
        if (!on && was) {
            const bool last = std::none_of(peers_.cbegin(), peers_.cend(), [](const Peer& p) { return p.waiting_since > 0; });
            if (last && m.contains(QStringLiteral("pos"))) emit waitOver(m.value(QStringLiteral("pos")).toDouble());
        }
        updateWaiting();
        return;
    }
    if (type != QLatin1String("state")) return;

    const QJsonObject a = m.value(QStringLiteral("anime")).toObject();
    try {
        const Anime anime = anime_from_json(json::Value::parse(QJsonDocument(a).toJson(QJsonDocument::Compact).toStdString()));
        if (anime.id.empty() || anime.provider.empty()) return;
        remote_anime_ = anime;
    } catch (...) {
        return;
    }
    const bool paused = m.value(QStringLiteral("paused")).toBool();
    // On their clock: how long ago they were at `pos` (clocks are a little off, so bounded)
    const double age = std::clamp(now_ms() - static_cast<qint64>(m.value(QStringLiteral("at")).toDouble()),
                                  qint64(0), qint64(3000)) / 1000.0;
    const double speed = std::clamp(m.value(QStringLiteral("speed")).toDouble(1), 0.25, 4.0); // 2.7.0 doesn't send it
    QVariantMap s;
    s[QStringLiteral("key")] = m.value(QStringLiteral("key")).toString();
    s[QStringLiteral("index")] = m.value(QStringLiteral("index")).toInt();
    s[QStringLiteral("position")] = m.value(QStringLiteral("pos")).toDouble() + (paused ? 0 : age * speed);
    s[QStringLiteral("speed")] = speed;
    s[QStringLiteral("paused")] = paused;
    s[QStringLiteral("title")] = QString::fromStdString(remote_anime_.title_ru.empty() ? remote_anime_.title_en
                                                                                      : remote_anime_.title_ru);
    s[QStringLiteral("by")] = name;
    s[QStringLiteral("action")] = m.value(QStringLiteral("act")).toString();
    setSynced(true);
    emit remoteState(s);
}

void WatchParty::share(PlayerSession* session, int index, double position, bool paused, double speed,
                       const QString& action) {
    if (!active() || !session) return;
    Anime a = session->anime();
    // Only what finding the title again needs; ntfy messages are limited to 4 KB
    a.description.clear();
    a.genres.clear();
    a.status.clear();
    QJsonObject m;
    m[QStringLiteral("type")] = QStringLiteral("state");
    m[QStringLiteral("key")] = session->key();
    m[QStringLiteral("anime")] = QJsonDocument::fromJson(QByteArray::fromStdString(anime_to_json(a).dump())).object();
    m[QStringLiteral("index")] = index;
    m[QStringLiteral("pos")] = std::max(0.0, position);
    m[QStringLiteral("paused")] = paused;
    m[QStringLiteral("speed")] = speed;
    // Merged with one not sent yet: a reminder must not hide what the user did
    m[QStringLiteral("act")] = action.isEmpty() ? pending_state_.value(QStringLiteral("act")).toString() : action;
    pending_state_ = m;
    remote_anime_ = session->anime();
    setSynced(true);
    const qint64 wait = last_state_ + STATE_GAP_MS - now_ms();
    if (wait <= 0) sendPendingState();
    else if (!state_timer_.isActive()) state_timer_.start(static_cast<int>(wait));
}

void WatchParty::sendPendingState() {
    if (pending_state_.isEmpty() || !connected_) return;
    QJsonObject m = pending_state_;
    pending_state_ = {};
    last_state_ = now_ms();
    send(m);
}

void WatchParty::send(QJsonObject m) {
    if (!active()) return;
    m[QStringLiteral("v")] = 1;
    m[QStringLiteral("from")] = self_;
    if (const QString name = Settings::instance()->partyName(); !name.isEmpty()) m[QStringLiteral("name")] = name;
    // Stamped as late as possible: the position in it is "now"
    m[QStringLiteral("at")] = static_cast<double>(now_ms());
    const QByteArray body = party::seal(key_, QJsonDocument(m).toJson(QJsonDocument::Compact)).toBase64();
    if (body.isEmpty()) return;
    if (body.size() > MAX_BODY) {
        Notifier::post(QStringLiteral("Не вдалося передати цей тайтл у кімнату: забагато даних"), true);
        return;
    }
    QNetworkRequest req(QUrl(QString::fromLatin1(RELAY) + topic_));
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Andub/") + QCoreApplication::applicationVersion());
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("text/plain"));
    req.setRawHeader("Cache", "no");     // not kept on the relay for latecomers
    req.setRawHeader("Firebase", "no");
    req.setTransferTimeout(15000);
    auto* reply = net_->post(req, body);
    connect(reply, &QNetworkReply::finished, this, [this, reply] { notifyFailure(reply); });
    last_sent_ = now_ms();
}

void WatchParty::setConnected(bool on) {
    if (on == connected_) return;
    connected_ = on;
    emit connectedChanged();
    if (on) sendPendingState();
}

void WatchParty::setSynced(bool on) {
    if (on == synced_) return;
    synced_ = on;
    emit syncedChanged();
}

void WatchParty::notifyFailure(QNetworkReply* reply) {
    reply->deleteLater();
    // 429: too many messages from this address; seeks and pauses are lost too
    if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 429)
        Notifier::post(QStringLiteral("Забагато повідомлень у кімнату. Зачекайте кілька секунд"), true);
}

QStringList WatchParty::reactions() {
    return {QStringLiteral("😂"), QStringLiteral("😍"), QStringLiteral("😮"), QStringLiteral("😭"), QStringLiteral("🔥"), QStringLiteral("👏")};
}

QStringList WatchParty::names() const {
    QStringList out;
    for (const Peer& p : peers_) out << shown_name(p.name);
    out.sort(Qt::CaseInsensitive);
    return out;
}

void WatchParty::say(const QString& text) {
    const QString t = clean(text, MAX_CHAT);
    if (!active() || t.isEmpty()) return;
    send({{"type", "chat"}, {"text", t}});
    emit chatReceived(shown_name(Settings::instance()->partyName()), t, true);
}

void WatchParty::react(const QString& emoji) {
    if (!active() || !reactions().contains(emoji) || now_ms() - last_reaction_ < REACTION_GAP_MS) return;
    last_reaction_ = now_ms();
    send({{"type", "react"}, {"emoji", emoji}});
    emit reactionReceived(QString(), emoji);
}

void WatchParty::setWaiting(bool on, double position) {
    if (!active() || on == waiting_) return;
    waiting_ = on;
    QJsonObject m{{"type", "wait"}, {"on", on}};
    if (!on) m[QStringLiteral("pos")] = std::max(0.0, position);
    send(m);
}

void WatchParty::updateWaiting() {
    QStringList who;
    for (const Peer& p : peers_) if (p.waiting_since > 0) who << shown_name(p.name);
    who.sort(Qt::CaseInsensitive);
    const QString text = who.join(QStringLiteral(", "));
    if (text == waiting_for_) return;
    waiting_for_ = text;
    emit waitingForChanged();
}

void WatchParty::seen(const QString& peer, const QString& name) {
    const bool added = !peers_.contains(peer);
    Peer& p = peers_[peer];
    p.heard = now_ms();
    const bool renamed = p.name != name;
    p.name = name;
    if (added || renamed) emit othersChanged();
}

void WatchParty::prunePeers() {
    const qint64 limit = now_ms() - GONE_MS;
    const auto before = peers_.size();
    peers_.removeIf([limit](const auto& it) { return it.value().heard < limit; });
    if (peers_.size() != before) emit othersChanged();
    // Somebody whose video never comes back doesn't stop the evening
    for (Peer& p : peers_) if (p.waiting_since > 0 && p.waiting_since < now_ms() - WAIT_MS) p.waiting_since = 0;
    updateWaiting();
}

Details* WatchParty::openRemote() const {
    if (remote_anime_.id.empty()) return nullptr;
    auto provider = ProviderRegistry::by_name(remote_anime_.provider);
    if (!provider) return nullptr;
    auto* d = new Details(remote_anime_, provider);
    QQmlEngine::setObjectOwnership(d, QQmlEngine::JavaScriptOwnership);
    return d;
}

bool WatchParty::forwardToRunning(const QString& link) {
    QLocalSocket socket;
    socket.connectToServer(links_server_name());
    if (!socket.waitForConnected(800)) return false;
    socket.write(link.toUtf8() + '\n');
    socket.waitForBytesWritten(800);
    socket.disconnectFromServer();
    return true;
}

void WatchParty::listenForLinks() {
    if (links_) return;
    links_ = new QLocalServer(this);
    links_->setSocketOptions(QLocalServer::UserAccessOption);
    if (!links_->listen(links_server_name())) return; // another copy already listens
    connect(links_, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket* s = links_->nextPendingConnection()) {
            connect(s, &QLocalSocket::disconnected, s, &QObject::deleteLater);
            connect(s, &QLocalSocket::readyRead, this, [this, s] {
                if (!s->canReadLine()) return;
                const QString link = QString::fromUtf8(s->readLine(4096)).trimmed();
                if (join(link)) emit linkOpened();
            });
        }
    });
}

} // namespace anime::app
