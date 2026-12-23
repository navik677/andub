#include "next_season.hpp"
#include "season_title.hpp"

namespace anime {

std::vector<Anime> find_same_title(BaseProvider& provider, const Anime& anime) {
    std::vector<Anime> out;
    try {
        for (const std::string& title : {anime.title_ru, anime.title_en}) {
            if (title.empty()) continue;
            const QString query = parse_season_title(title).query;
            if (query.size() < 3) continue;
            const auto found = provider.search(query.toStdString(), 30);
            for (int i : pick_same_title(anime, found)) out.push_back(found[static_cast<size_t>(i)]);
            if (!out.empty()) break;
        }
    } catch (...) {
    }
    return out;
}

Anime find_next_season(BaseProvider& provider, const Anime& anime) {
    try {
        if (auto known = provider.known_sequel(anime)) return *known;
        for (const std::string& title : {anime.title_ru, anime.title_en}) {
            if (title.empty()) continue;
            const QString query = parse_season_title(title).query;
            if (query.size() < 3) continue;
            const auto found = provider.search(query.toStdString(), 30);
            const int i = pick_next_season(anime, found);
            if (i >= 0) return found[static_cast<size_t>(i)];
        }
    } catch (...) {
    }
    return {};
}

} // namespace anime
