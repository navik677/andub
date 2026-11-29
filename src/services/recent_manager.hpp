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
};

class RecentManager {
public:
    static std::vector<RecentEntry> list();
    // Adds or refreshes a title. updated == 0 means now.
    static void touch(RecentEntry entry);
    static bool contains(const std::string& provider, const std::string& anime_id);
    static void remove(const std::string& provider, const std::string& anime_id);
};

} // namespace anime
