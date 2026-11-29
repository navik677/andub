#include "next_season.hpp"
#include "season_title.hpp"

namespace anime {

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
