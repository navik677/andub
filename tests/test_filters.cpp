// Client-side catalog filtering: normalizers, matches() and sort_items().
#include <cstdio>
#include <cstdlib>
#include "models/catalog_match.hpp"
#include "services/air_schedule.hpp"
#include "services/season_title.hpp"
#include "services/update_info.hpp"

using namespace anime;

static int failures = 0;
#define CHECK(cond)                                                                 \
    do {                                                                            \
        if (!(cond)) {                                                              \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);             \
            ++failures;                                                             \
        }                                                                           \
    } while (0)

static Anime make(const char* title, int year, Kind kind, Airing airing, int age, double score,
                  std::vector<std::string> genres = {}) {
    Anime a;
    a.id = title;
    a.title_ru = title;
    a.year = year;
    a.kind = kind;
    a.airing = airing;
    a.age = age;
    a.score = score;
    a.genres = std::move(genres);
    return a;
}

int main() {
    // --- normalizers
    CHECK(parse_kind("ТВ") == Kind::TV);
    CHECK(parse_kind("TV Сериал") == Kind::TV);
    CHECK(parse_kind("Фильм") == Kind::Movie);
    CHECK(parse_kind("OVA") == Kind::OVA);
    CHECK(parse_kind("ONA") == Kind::ONA);
    CHECK(parse_kind("TV_SPECIAL") == Kind::Special);
    CHECK(parse_kind("ТВ-спэшл") == Kind::Special);
    CHECK(parse_kind("") == Kind::Unknown);

    CHECK(parse_airing("Аниме Ongoing") == Airing::Ongoing);
    CHECK(parse_airing("В эфире") == Airing::Ongoing);
    CHECK(parse_airing("released") == Airing::Finished);
    CHECK(parse_airing("anons") == Airing::Announced);
    CHECK(airing_from_episode_counts(9, 12) == Airing::Ongoing);
    CHECK(airing_from_episode_counts(12, 12) == Airing::Finished);

    CHECK(parse_age("PG-13") == 12);
    CHECK(parse_age("R+") == 18);
    CHECK(parse_age("16+") == 16);
    CHECK(parse_age("R16_PLUS") == 16);
    CHECK(parse_age("Rx") == 18);
    CHECK(parse_age("") == -1);

    CHECK(season_from_month(12) == Season::Winter);
    CHECK(season_from_month(4) == Season::Spring);
    CHECK(season_from_month(10) == Season::Autumn);
    CHECK(parse_season("FALL") == Season::Autumn);
    CHECK(parse_season("Весна") == Season::Spring);

    CHECK(parse_score("★ 7,5") > 7.4 && parse_score("★ 7,5") < 7.6);
    CHECK(parse_score("4.6", 5.0) > 9.1);
    CHECK(parse_score("12500") < 0); // popularity count, not a score

    // --- genres across languages and spellings
    CHECK(genre_matches("Комедія", "Комедия"));
    CHECK(genre_matches("комедия", "Комедия"));
    CHECK(genre_matches("Сьонен", "Сёнен"));
    CHECK(genre_matches("Сенен", "Сёнен"));
    CHECK(!genre_matches("Сёдзе-ай", "Сёдзе"));
    CHECK(!genre_matches("Драма", "Комедия"));

    // --- matches(): client checks only what the server didn't do
    FilterSupport none;
    MetaSupport all{true, true, true, true, true, true, true};
    Anime tv2020 = make("A", 2020, Kind::TV, Airing::Finished, 16, 8.0, {"Комедия", "Школа"});
    Anime movie2015 = make("B", 2015, Kind::Movie, Airing::Finished, 12, 7.0, {"Драма"});
    Anime unknown = make("C", 0, Kind::Unknown, Airing::Unknown, -1, -1);

    CatalogFilter f;
    f.year_from = 2018;
    CHECK(matches(tv2020, f, none, all));
    CHECK(!matches(movie2015, f, none, all));
    CHECK(!matches(unknown, f, none, all)); // unknown year never matches an active filter
    FilterSupport years_on_server;
    years_on_server.years = true;
    CHECK(matches(movie2015, f, years_on_server, all)); // trust the server

    f = {};
    f.kinds = {Kind::Movie, Kind::OVA};
    CHECK(matches(movie2015, f, none, all));
    CHECK(!matches(tv2020, f, none, all));

    f = {};
    f.max_age = 12;
    CHECK(matches(movie2015, f, none, all));
    CHECK(!matches(tv2020, f, none, all));

    f = {};
    f.genres = {"Комедия", "Школа"};
    CHECK(matches(tv2020, f, none, all));
    f.genres = {"Комедия", "Драма"};
    CHECK(!matches(tv2020, f, none, all)); // every genre must match
    MetaSupport no_genres = all;
    no_genres.genres = false;
    CHECK(matches(unknown, f, none, no_genres)); // site doesn't list genres: server searched by it

    // --- sorting
    std::vector<Anime> list{unknown, movie2015, tv2020};
    sort_items(list, SortOrder::Rating);
    CHECK(list[0].id == "A" && list[1].id == "B" && list[2].id == "C");
    sort_items(list, SortOrder::YearAsc);
    CHECK(list[0].id == "B" && list[1].id == "A" && list[2].id == "C"); // unknown year last
    sort_items(list, SortOrder::YearDesc);
    CHECK(list[0].id == "A" && list[1].id == "B");
    sort_items(list, SortOrder::Title);
    CHECK(list[0].id == "A" && list[1].id == "B" && list[2].id == "C");

    // --- updates: only a newer, published release with a hashed installer from our repo
    CHECK(newer_version("v2.10.0", "2.9.9"));
    CHECK(newer_version("2.5", "2.4.9"));
    CHECK(!newer_version("v2.4.1", "2.4.1"));
    CHECK(!newer_version("v2.4.0", "2.4.1"));
    CHECK(!newer_version("nightly", "2.4.1"));
    CHECK(!newer_version("v2.5.0-beta", "2.4.1"));
    {
        const std::string prefix = "https://github.com/navik677/andub/releases/download/";
        const std::string hash(64, 'A');
        auto release = [&](const std::string& url, const std::string& digest, const std::string& extra = "") {
            return "{\"tag_name\":\"v9.0.0\",\"html_url\":\"x\"" + extra + ",\"assets\":[{\"name\":\"Andub-Setup-x86_64.exe\","
                   "\"browser_download_url\":\"" + url + "\",\"digest\":\"" + digest + "\"}]}";
        };
        auto ok = parse_release(release(prefix + "v9.0.0/Andub-Setup-x86_64.exe", "sha256:" + hash), "2.4.1", prefix);
        CHECK(ok.valid() && ok.installable() && ok.version == "9.0.0" && ok.sha256 == std::string(64, 'a'));
        CHECK(!parse_release(release("https://evil.example/a.exe", "sha256:" + hash), "2.4.1", prefix).installable());
        CHECK(!parse_release(release(prefix + "v9.0.0/a.exe", ""), "2.4.1", prefix).installable());
        CHECK(!parse_release(release(prefix + "v9.0.0/a.exe", "sha256:123"), "2.4.1", prefix).installable());
        CHECK(!parse_release(release(prefix + "v9.0.0/a.exe", "sha256:" + hash, ",\"prerelease\":true"), "2.4.1", prefix).valid());
        CHECK(!parse_release(release(prefix + "v9.0.0/a.exe", "sha256:" + hash), "9.0.0", prefix).valid());
        CHECK(!parse_release("{\"message\":\"Not Found\"}", "2.4.1", prefix).valid());
        auto manifest = [&](const std::string& v, const std::string& url, const std::string& h) {
            return "{\"version\":\"" + v + "\",\"url\":\"" + url + "\",\"sha256\":\"" + h + "\",\"page\":\"p\"}";
        };
        const std::string good = prefix + "v9.0.0/Andub-Setup-x86_64.exe";
        CHECK(parse_manifest(manifest("9.0.0", good, hash), "2.6.0", prefix).installable());
        CHECK(!parse_manifest(manifest("2.6.0", good, hash), "2.6.0", prefix).valid());
        CHECK(!parse_manifest(manifest("9.0.0", "https://evil.example/a.exe", hash), "2.6.0", prefix).installable());
        CHECK(!parse_manifest(manifest("9.0.0", good, "zz"), "2.6.0", prefix).installable());
        for (const char* other : {"<html>not json</html>", "{}", "[]", ""}) {
            bool thrown = false;
            try { parse_manifest(other, "2.6.0", prefix); } catch (...) { thrown = true; }
            CHECK(thrown);
        }
    }

    // --- season marks in titles
    {
        struct T { const char* title; const char* base; int season, part; };
        const T cases[] = {
            {"Операция: Семейка Ёдзакура", "операция семейка едзакура", 1, 1},
            {"Операция: Семейка Ёдзакура 2", "операция семейка едзакура", 2, 1},
            {"Операция: Семейка Ёдзакура 2. Часть 2", "операция семейка едзакура", 2, 2},
            {"Операция: Семейка Ёдзакура [ТВ-2, часть 2]", "операция семейка едзакура", 2, 2},
            {"Титосэ в бутылке [ТВ-2]", "титосэ в бутылке", 2, 1},
            {"Титосэ в бутылке [ТВ-1]", "титосэ в бутылке", 1, 1},
            {"Ледяная стена (второй сезон)", "ледяная стена", 2, 1},
            {"Вечная воля (четвёртый сезон) [1-3 из 12]", "вечная воля", 4, 1},
            {"Ледяная стена 2 Сезон", "ледяная стена", 2, 1},
            {"Наруто: Ураганні хроніки 2 сезон", "наруто ураганні хроніки", 2, 1},
            {"Магістр диявольського культу (другий сезон)", "магістр диявольського культу", 2, 1},
            {"Yozakura-san Chi no Daisakusen 2nd Season Part 2", "yozakura san chi no daisakusen", 2, 2},
            {"Mushoku Tensei Season 2", "mushoku tensei", 2, 1},
            {"Overlord IV", "overlord", 4, 1},
            {"Ранма 1/2 (2024) 3", "ранма 1 2 2024", 3, 1},
            {"Ранма 1/2", "ранма 1 2", 1, 1},
            {"86", "86", 1, 1},
            {"Моб Психо 100", "моб психо 100", 1, 1},
            {"Моб Психо 100 2", "моб психо 100 2", 1, 1}, // unsure -> not a season
            {"Стальной алхимик", "стальной алхимик", 1, 1},
            {"Вторая часть моей жизни", "моей жизни", 1, 2}, // mark at the start: base differs from any sequel's
        };
        for (const auto& c : cases) {
            const auto r = parse_season_title(c.title);
            if (r.base.toStdString() != c.base || r.season != c.season || r.part != c.part) {
                std::printf("FAIL season '%s' -> '%s' s%d p%d\n", c.title, r.base.toStdString().c_str(), r.season, r.part);
                ++failures;
            }
        }
        auto t = [](const char* id, const char* ru, const char* en = "", Kind k = Kind::TV) {
            Anime a;
            a.id = id; a.title_ru = ru; a.title_en = en; a.kind = k;
            return a;
        };
        const std::vector<Anime> list = {
            t("3", "Клинок [ТВ-3]"), t("2b", "Клинок [ТВ-2, часть 2]"), t("2", "Клинок [ТВ-2]"), t("1", "Клинок [ТВ-1]"),
            t("m", "Клинок 2", "", Kind::Movie), t("x", "Клинок судьбы 2"),
        };
        auto next = [&](const Anime& a) { const int i = pick_next_season(a, list); return i < 0 ? std::string() : list[static_cast<size_t>(i)].id; };
        CHECK(next(list[3]) == "2");
        CHECK(next(list[2]) == "2b");
        CHECK(next(list[1]) == "3");
        CHECK(next(list[0]).empty());
        CHECK(next(t("y", "Клинок судьбы")) == "x");
        CHECK(next(t("z", "Другое")).empty());
        // the mark may be in only one of the two titles
        CHECK(pick_next_season(t("a", "Герой", "Hero"), {t("b", "Герой", "Hero 2nd Season")}) == 0);
        // a skipped season is not a continuation
        CHECK(pick_next_season(t("a", "Герой"), {t("c", "Герой 3")}) == -1);
    }

    // --- the same title at another source
    {
        auto t = [](const char* ru, const char* en, int year, Kind kind = Kind::TV) {
            Anime a;
            a.title_ru = ru;
            a.title_en = en;
            a.year = year;
            a.kind = kind;
            return a;
        };
        const Anime cur = t("Герой щита 2", "Tate no Yuusha 2nd Season", 2022);
        const auto same = [&](const Anime& c) { return pick_same_title(cur, {c}).size() == 1; };
        CHECK(same(t("Герой щита [ТВ-2]", "", 2022)));
        CHECK(same(t("Герой щита (2 сезон)", "", 0, Kind::Unknown)));
        CHECK(same(t("Герой щита: другий сезон", "Tate no Yuusha 2", 2021)));
        CHECK(!same(t("Герой щита", "Tate no Yuusha", 2022)));
        CHECK(!same(t("Герой щита 3", "", 2023)));
        CHECK(!same(t("Герой щита 2", "", 2010)));
        CHECK(!same(t("Герой щита 2", "", 2022, Kind::Movie)));
        CHECK(!same(t("Інший герой 2", "", 2022)));
    }

    // --- countdown to the next episode
    {
        const auto found = json::Value::parse(R"([
            {"id": 1, "name": "Ao Ashi", "russian": "Аой Ашито", "kind": "tv", "aired_on": "2022-04-09"},
            {"id": 2, "name": "Ao Ashi 2nd Season", "russian": "Аой Ашито 2", "kind": "tv", "aired_on": "2026-10-04"},
            {"id": 3, "name": "Kaijuu", "russian": null, "kind": "tv", "aired_on": null}])");
        Anime a;
        a.title_ru = "Аой Ашито [ТВ-2]";
        a.year = 2026;
        CHECK(pick_mal_id(a, found) == 2);
        a.title_ru = "Аой Ашито 3";
        CHECK(pick_mal_id(a, found) == 0);
        a.title_ru = "";
        a.title_en = "Kaijuu";
        CHECK(pick_mal_id(a, found) == 3);
        CHECK(pick_mal_id(a, json::Value::parse("[]")) == 0);

        const auto next = parse_next_episode(json::Value::parse(
            R"({"data":{"Media":{"nextAiringEpisode":{"airingAt":1806840000,"episode":1181}}}})"));
        CHECK(next && next->episode == 1181 && next->airs_at == 1806840000);
        CHECK(!parse_next_episode(json::Value::parse(R"({"data":{"Media":{"nextAiringEpisode":null}}})")));
        CHECK(!parse_next_episode(json::Value::parse(R"({"data":{"Media":null}})")));
    }

    if (failures) {
        std::printf("%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("All filter checks passed\n");
    return 0;
}
