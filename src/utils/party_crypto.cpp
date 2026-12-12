#include "party_crypto.hpp"

#include <QCryptographicHash>
#include <QRandomGenerator>
#include <QRegularExpression>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <bcrypt.h>

namespace anime::party {

namespace {

constexpr int SECRET = 16, NONCE = 12, TAG = 16;
constexpr auto B64 = QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals;

QByteArray random_bytes(int n) {
    QByteArray out(n, Qt::Uninitialized);
    BCryptGenRandom(nullptr, reinterpret_cast<PUCHAR>(out.data()), static_cast<ULONG>(n),
                    BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    return out;
}

QByteArray derive(const char* purpose, const QByteArray& secret) {
    return QCryptographicHash::hash(QByteArray("andub/") + purpose + '/' + secret, QCryptographicHash::Sha256);
}

// AES-GCM key handle, closed with the object
struct GcmKey {
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_KEY_HANDLE key = nullptr;
    explicit GcmKey(const QByteArray& k) {
        if (k.size() != 32) return;
        if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_AES_ALGORITHM, nullptr, 0))) return;
        if (!BCRYPT_SUCCESS(BCryptSetProperty(alg, BCRYPT_CHAINING_MODE,
                                              reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(BCRYPT_CHAIN_MODE_GCM)),
                                              sizeof(BCRYPT_CHAIN_MODE_GCM), 0)))
            return;
        BCryptGenerateSymmetricKey(alg, &key, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char*>(k.data())),
                                   static_cast<ULONG>(k.size()), 0);
    }
    ~GcmKey() {
        if (key) BCryptDestroyKey(key);
        if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    }
    GcmKey(const GcmKey&) = delete;
    GcmKey& operator=(const GcmKey&) = delete;
};

} // namespace

QByteArray new_secret() { return random_bytes(SECRET); }

QString code_of(const QByteArray& secret) { return QString::fromLatin1(secret.toBase64(B64)); }

QByteArray secret_from_text(const QString& text) {
    // A run of exactly 22 URL-safe base64 characters; the last one wins, so a
    // link's own path parts never get picked
    static const QRegularExpression re(QStringLiteral("(?<![A-Za-z0-9_-])[A-Za-z0-9_-]{22}(?![A-Za-z0-9_-])"));
    QString found;
    for (auto it = re.globalMatch(text); it.hasNext();) found = it.next().captured(0);
    if (found.isEmpty()) return {};
    const auto r = QByteArray::fromBase64Encoding(found.toLatin1(), B64 | QByteArray::AbortOnBase64DecodingErrors);
    return r && r.decoded.size() == SECRET ? r.decoded : QByteArray();
}

QString topic_of(const QByteArray& secret) {
    return QStringLiteral("andub-") + QString::fromLatin1(derive("topic", secret).toHex().left(32));
}

QByteArray key_of(const QByteArray& secret) { return derive("key", secret); }

QByteArray seal(const QByteArray& key, const QByteArray& plain) {
    GcmKey k(key);
    if (!k.key) return {};
    QByteArray nonce = random_bytes(NONCE), tag(TAG, Qt::Uninitialized), cipher(plain.size(), Qt::Uninitialized);
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
    BCRYPT_INIT_AUTH_MODE_INFO(info);
    info.pbNonce = reinterpret_cast<PUCHAR>(nonce.data());
    info.cbNonce = NONCE;
    info.pbTag = reinterpret_cast<PUCHAR>(tag.data());
    info.cbTag = TAG;
    ULONG written = 0;
    if (!BCRYPT_SUCCESS(BCryptEncrypt(k.key, reinterpret_cast<PUCHAR>(const_cast<char*>(plain.data())),
                                      static_cast<ULONG>(plain.size()), &info, nullptr, 0,
                                      reinterpret_cast<PUCHAR>(cipher.data()), static_cast<ULONG>(cipher.size()),
                                      &written, 0)))
        return {};
    return nonce + cipher + tag;
}

std::optional<QByteArray> open(const QByteArray& key, const QByteArray& sealed) {
    if (sealed.size() < NONCE + TAG) return std::nullopt;
    GcmKey k(key);
    if (!k.key) return std::nullopt;
    QByteArray nonce = sealed.left(NONCE), tag = sealed.right(TAG);
    QByteArray cipher = sealed.mid(NONCE, sealed.size() - NONCE - TAG), plain(cipher.size(), Qt::Uninitialized);
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
    BCRYPT_INIT_AUTH_MODE_INFO(info);
    info.pbNonce = reinterpret_cast<PUCHAR>(nonce.data());
    info.cbNonce = NONCE;
    info.pbTag = reinterpret_cast<PUCHAR>(tag.data());
    info.cbTag = TAG;
    ULONG written = 0;
    if (!BCRYPT_SUCCESS(BCryptDecrypt(k.key, reinterpret_cast<PUCHAR>(cipher.data()), static_cast<ULONG>(cipher.size()),
                                      &info, nullptr, 0, reinterpret_cast<PUCHAR>(plain.data()),
                                      static_cast<ULONG>(plain.size()), &written, 0)))
        return std::nullopt;
    return plain;
}

} // namespace anime::party
