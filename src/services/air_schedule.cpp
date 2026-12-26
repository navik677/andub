#include "air_schedule.hpp"

#include <QUrl>
#include <cstdlib>
#include <set>
#include <vector>
#include "season_title.hpp"
#include "../utils/http_client.hpp"

namespace anime {

int pick_mal_id(const Anime& anime, const json::Value& results) {
    std::vector<Anime> found;
    std::vector<int> ids;
    for (size_t i = 0; i < results.size(); ++i) {
        const auto& r = results[i];
        Anime a;
        a.title_ru = r["russian"].get_str();
        a.title_en = r["name"].get_str();
        a.kind = parse_kind(r["kind"].get_str());
        a.year = std::atoi(r["aired_on"].get_str().substr(0, 4).c_str());
        found.push_back(std::move(a));
        ids.push_back(r["id"].get_int());
    }
    const auto same = pick_same_title(anime, found);
    return same.empty() ? 0 : ids[static_cast<size_t>(same.front())];
}

std::optional<NextEpisode> parse_next_episode(const json::Value& answer) {
    const auto& next = answer["data"]["Media"]["nextAiringEpisode"];
    if (!next.is_object()) return std::nullopt;
    NextEpisode n;
    n.episode = next["episode"].get_int();
    n.airs_at = static_cast<long long>(next["airingAt"].get_double());
    if (n.episode <= 0 || n.airs_at <= 0) return std::nullopt;
    return n;
}

AirLookup find_next_episode(const Anime& anime) {
    AirLookup out;
    try {
        std::set<QString> asked;
        int id = 0;
        for (const std::string& title : {anime.title_ru, anime.title_en}) {
            const QString query = parse_season_title(title).query;
            if (query.size() < 2 || !asked.insert(query).second) continue;
            const auto resp = http::Client::get("https://shikimori.io/api/animes?limit=30&status=ongoing,anons&search=" +
                                                    QUrl::toPercentEncoding(query).toStdString(),
                                                {{"User-Agent", "Andub"}, {"Accept", "application/json"}});
            if (!resp.success()) return out;
            id = pick_mal_id(anime, json::Value::parse(resp.body));
            if (id > 0) break;
        }
        if (id > 0) {
            json::Value body;
            body["query"] = "query($id: Int) { Media(idMal: $id, type: ANIME) { nextAiringEpisode { airingAt episode } } }";
            body["variables"]["id"] = id;
            const auto resp = http::Client::post("https://graphql.anilist.co", body.dump(),
                                                 {{"Content-Type", "application/json"}, {"Accept", "application/json"}});
            // 404: AniList doesn't have the title, asking again won't help
            if (!resp.success() && resp.status_code != 404) return out;
            if (resp.success()) out.next = parse_next_episode(json::Value::parse(resp.body));
        }
        out.ok = true;
    } catch (...) {
        out = {};
    }
    return out;
}

} // namespace anime
