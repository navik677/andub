#pragma once

// When the next episode of a title airs in Japan (the sites themselves don't
// say, and their dubs follow some hours or days later).

#include <optional>
#include <string>
#include "../models/anime.hpp"
#include "../utils/json.hpp"

namespace anime {

struct NextEpisode {
    int episode = 0;
    long long airs_at = 0; // unix time
};

// Shikimori's id (the same as MyAnimeList's) of the title among search results,
// 0 if none is certainly the same season.
int pick_mal_id(const Anime& anime, const json::Value& shikimori_results);

// From AniList's answer; nothing when no date is announced
std::optional<NextEpisode> parse_next_episode(const json::Value& anilist_answer);

struct AirLookup {
    bool ok = false; // false: a request failed, worth asking again later
    std::optional<NextEpisode> next;
};

// Shikimori knows the Russian titles, AniList the exact times (Shikimori's own
// date is the last one plus a week, which is wrong around breaks). Blocking.
AirLookup find_next_episode(const Anime& anime);

} // namespace anime
