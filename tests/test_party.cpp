// Watch-together room codes and message sealing.
#include <cstdio>
#include "utils/party_crypto.hpp"

using namespace anime::party;

static int failures = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                 \
        }                                                               \
    } while (0)

int main() {
    const QByteArray s = new_secret();
    CHECK(s.size() == 16);
    CHECK(new_secret() != s);
    const QString code = code_of(s);
    CHECK(code.size() == 22);

    // The code is found in every form it travels in
    CHECK(secret_from_text(code) == s);
    CHECK(secret_from_text("  " + code + "\n") == s);
    CHECK(secret_from_text("https://navik677.github.io/andub/watch/#" + code) == s);
    CHECK(secret_from_text("andub://watch/" + code) == s);
    CHECK(secret_from_text("andub://watch/" + code + "/") == s);
    CHECK(secret_from_text("Дивимось? https://navik677.github.io/andub/watch/#" + code + " о 20:00") == s);
    CHECK(secret_from_text("").isEmpty());
    CHECK(secret_from_text("https://navik677.github.io/andub/watch/").isEmpty());
    CHECK(secret_from_text(code.left(21)).isEmpty());
    CHECK(secret_from_text(code + "x").isEmpty());

    // Everyone with the code lands on the same channel and key; others don't
    const QByteArray other = new_secret();
    CHECK(topic_of(s) == topic_of(secret_from_text(code)));
    CHECK(topic_of(s) != topic_of(other));
    CHECK(topic_of(s).startsWith("andub-") && topic_of(s).size() == 38);
    CHECK(!topic_of(s).contains(code));
    CHECK(key_of(s).size() == 32 && key_of(s) != key_of(other));

    const QByteArray msg = QStringLiteral("{\"type\":\"state\",\"title\":\"Ледяная стена\"}").toUtf8();
    const QByteArray sealed = seal(key_of(s), msg);
    CHECK(sealed.size() == msg.size() + 28);
    CHECK(!sealed.contains("state"));
    CHECK(seal(key_of(s), msg) != sealed); // fresh nonce each time
    const auto back = open(key_of(s), sealed);
    CHECK(back && *back == msg);
    CHECK(!open(key_of(other), sealed));
    QByteArray altered = sealed;
    altered[20] = static_cast<char>(altered[20] ^ 1);
    CHECK(!open(key_of(s), altered));
    CHECK(!open(key_of(s), sealed.left(20)));
    CHECK(!open(key_of(s), QByteArray()));
    const auto empty = open(key_of(s), seal(key_of(s), QByteArray()));
    CHECK(empty && empty->isEmpty());

    if (failures) {
        std::printf("%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("All party checks passed\n");
    return 0;
}
