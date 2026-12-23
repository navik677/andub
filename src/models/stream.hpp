#pragma once

#include <cstdlib>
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

    // The chosen quality, else the closest one below it, else the best.
    // An empty label means the best there is.
    const Quality* preferred(const std::string& label) const {
        if (label.empty()) return best();
        const int want = std::atoi(label.c_str());
        const Quality* below = nullptr;
        for (const auto& q : qualities) {
            if (q.url.empty()) continue;
            if (q.label == label) return &q;
            const int h = std::atoi(q.label.c_str());
            if (h > 0 && h < want && (!below || h > std::atoi(below->label.c_str()))) below = &q;
        }
        return below ? below : best();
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
