#pragma once

#include <string>
#include <vector>
#include "../models/anime.hpp"

namespace anime {

// One title the viewer has watched, newest first in recent.json
struct RecentEntry {
    Anime anime;
    std::string episode;     // the episode to continue with
    double position = 0;     // seconds into it, 0 = from the beginning
    double duration = 0;
    int total = 0;           // known episodes
    bool finished = false;   // nothing left to continue
    long long updated = 0;   // unix time
    Anime next;                  // the next season, once found (empty id = none)
    bool next_dismissed = false; // the viewer took the suggestion off
    long long next_checked = 0;  // unix time of the last lookup
};

class RecentManager {
public:
    static std::vector<RecentEntry> list();
    // Adds or refreshes a title. updated == 0 means now.
    static void touch(RecentEntry entry);
    static bool contains(const std::string& provider, const std::string& anime_id);
    static void set_next(const std::string& provider, const std::string& anime_id, const Anime& next);
    static void dismiss_next(const std::string& provider, const std::string& anime_id);
    static void remove(const std::string& provider, const std::string& anime_id);
};

} // namespace anime
