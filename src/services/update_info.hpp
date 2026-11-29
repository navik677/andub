#pragma once

// Reading update.json of the latest release (or GitHub's API reply for it): is
// it newer, and which file to get.

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <string>
#include <vector>
#include "../utils/json.hpp"

namespace anime {

struct UpdateInfo {
    std::string version;  // "2.5.0"
    std::string page;     // release page
    std::string url;      // Andub-Setup-x86_64.exe
    std::string sha256;   // lowercase hex, published by GitHub
    bool valid() const { return !version.empty(); }
    // Only a file with a known hash is ever downloaded
    bool installable() const { return !url.empty() && sha256.size() == 64; }
};

// "v2.10.1" -> {2, 10, 1}; empty when it isn't a plain version
inline std::vector<int> parse_version(std::string s) {
    if (!s.empty() && (s[0] == 'v' || s[0] == 'V')) s.erase(0, 1);
    std::vector<int> out;
    size_t i = 0;
    while (i < s.size()) {
        size_t start = i;
        int n = 0;
        while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i])) && i - start < 6) n = n * 10 + (s[i++] - '0');
        if (i == start) return {};
        out.push_back(n);
        if (i == s.size()) break;
        if (s[i++] != '.' || i == s.size()) return {};
    }
    while (!out.empty() && out.size() < 3) out.push_back(0);
    return out;
}

inline bool newer_version(const std::string& candidate, const std::string& current) {
    const auto a = parse_version(candidate), b = parse_version(current);
    return !a.empty() && !b.empty() && a > b;
}

// Lowercased when it is a SHA-256 in hex, else empty
inline std::string clean_sha256(std::string h) {
    std::transform(h.begin(), h.end(), h.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const bool hex = std::all_of(h.begin(), h.end(), [](unsigned char c) { return std::isxdigit(c); });
    return hex && h.size() == 64 ? h : std::string();
}

// update.json, written by CI next to the installer:
// {"version": "2.6.1", "url": "...", "sha256": "...", "page": "..."}
inline UpdateInfo parse_manifest(const std::string& body, const std::string& current, const std::string& url_prefix) {
    UpdateInfo info;
    const auto root = json::Value::parse(body);
    // Some other page (a Wi-Fi login, say) must not pass for "up to date"
    if (!root.is_object() || root["version"].get_str().empty()) throw std::runtime_error("not an update manifest");
    if (!newer_version(root["version"].get_str(), current)) return info;
    info.version = root["version"].get_str();
    info.page = root["page"].get_str();
    const std::string url = root["url"].get_str(), hash = clean_sha256(root["sha256"].get_str());
    if (url.rfind(url_prefix, 0) == 0 && !hash.empty()) {
        info.url = url;
        info.sha256 = hash;
    }
    return info;
}

inline UpdateInfo parse_release(const std::string& body, const std::string& current, const std::string& url_prefix) {
    const std::string asset_name = "Andub-Setup-x86_64.exe";
    UpdateInfo info;
    const auto root = json::Value::parse(body);
    if (!root.is_object() || root["draft"].get_bool() || root["prerelease"].get_bool()) return info;
    const std::string tag = root["tag_name"].get_str();
    if (!newer_version(tag, current)) return info;
    info.version = tag[0] == 'v' || tag[0] == 'V' ? tag.substr(1) : tag;
    info.page = root["html_url"].get_str();
    const auto assets = root["assets"];
    for (size_t i = 0; i < assets.size(); ++i) {
        if (assets[i]["name"].get_str() != asset_name) continue;
        const std::string url = assets[i]["browser_download_url"].get_str();
        std::string digest = assets[i]["digest"].get_str();
        if (url.rfind(url_prefix, 0) != 0 || digest.rfind("sha256:", 0) != 0) continue;
        digest = clean_sha256(digest.substr(7));
        if (digest.empty()) continue;
        info.url = url;
        info.sha256 = digest;
    }
    return info;
}

} // namespace anime
