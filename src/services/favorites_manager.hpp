#pragma once

#include <string>
#include <vector>
#include "../models/anime.hpp"

namespace anime {

// A title the viewer keeps in one of their lists (favorites.json, newest first)
struct SavedTitle {
    Anime anime;
    std::string list = "favorite"; // "favorite" | "watching" | "planned" | "dropped"
    // For "+1 серія": how many episodes there were when the viewer last opened
    // the title, and how many the source has now. 0 = not counted yet.
    int seen = 0;
    int latest = 0;
    long long checked = 0;         // unix time of the last count

    int fresh() const { return seen > 0 && latest > seen ? latest - seen : 0; }
};

class FavoritesManager {
public:
    static std::vector<SavedTitle> entries();
    // The list a title is in, "" if none
    static std::string list_of(const std::string& provider, const std::string& anime_id);
    // Moves a title to a list; "" takes it off
    static void set_list(const Anime& anime, const std::string& list);

    // The source has `count` episodes. Returns how many came out since the
    // previous count (0 the first time).
    static int record_count(const std::string& provider, const std::string& anime_id, int count);
    // The viewer has opened the title and seen its `count` episodes. True if
    // that changed anything.
    static bool mark_seen(const std::string& provider, const std::string& anime_id, int count);
};

} // namespace anime
