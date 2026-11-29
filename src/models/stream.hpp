#pragma once

#include <string>
#include <vector>
#include <map>

namespace anime {

struct Quality {
    std::string label;  // "1080p", "720p", "480p"
    std::string url;    // stream URL (.m3u8 or .mp4)
    std::map<std::string, std::string> headers;
};

struct Stream {
    std::vector<Quality> qualities;

    const Quality* best() const {
        for (const auto& target : {"1080p", "720p", "480p", "360p"}) {
            for (const auto& q : qualities) {
                if (q.label == target) return &q;
            }
        }
        return qualities.empty() ? nullptr : &qualities[0];
    }

    // Another quality to try when `failed_url` doesn't play
    const Quality* alternative(const std::string& failed_url) const {
        for (const auto& target : {"720p", "480p", "1080p", "360p"}) {
            for (const auto& q : qualities) {
                if (q.label == target && !q.url.empty() && q.url != failed_url) return &q;
            }
        }
        for (const auto& q : qualities) {
            if (!q.url.empty() && q.url != failed_url) return &q;
        }
        return nullptr;
    }
};

} // namespace anime
