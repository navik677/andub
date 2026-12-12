#pragma once

// Watch-together rooms. A room is one random secret, shared as a 22-character
// code (base64url of 16 bytes). Everything else comes from it: the relay
// channel's name and the AES-256-GCM key, so the relay only sees ciphertext
// on a channel nobody can guess.

#include <QByteArray>
#include <QString>
#include <optional>

namespace anime::party {

QByteArray new_secret();                       // 16 random bytes
QString code_of(const QByteArray& secret);     // 22 characters, URL-safe
// The code inside a pasted link (https://…/watch/#CODE, andub://watch/CODE) or
// the bare code; empty when there is none
QByteArray secret_from_text(const QString& text);

QString topic_of(const QByteArray& secret);    // relay channel name
QByteArray key_of(const QByteArray& secret);   // 32-byte AES key

// nonce (12) | ciphertext | tag (16)
QByteArray seal(const QByteArray& key, const QByteArray& plain);
// Empty optional when the message was not sealed with this key or was altered
std::optional<QByteArray> open(const QByteArray& key, const QByteArray& sealed);

} // namespace anime::party
