#pragma once

#include "../models/anime.hpp"
#include "../providers/base_provider.hpp"

namespace anime {

// The next season of a title on the same source; an Anime without an id when
// there is none (or none that is certain). Blocking: call from a worker.
Anime find_next_season(BaseProvider& provider, const Anime& anime);

} // namespace anime
