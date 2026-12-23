#pragma once

#include "../models/anime.hpp"
#include "../providers/base_provider.hpp"

namespace anime {

// The next season of a title on the same source; an Anime without an id when
// there is none (or none that is certain). Blocking: call from a worker.
// The same title at another source (empty if it isn't there). Blocking.
std::vector<Anime> find_same_title(BaseProvider& provider, const Anime& anime);

Anime find_next_season(BaseProvider& provider, const Anime& anime);

} // namespace anime
