#include "recent_manager.hpp"
#include "../models/anime_json.hpp"
#include "../utils/paths.hpp"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>

namespace anime {

namespace {

constexpr size_t MAX_ENTRIES = 60;
std::mutex g_mutex;

std::string file() { return paths::config_file("recent.json"); }

std::vector<RecentEntry> load() {
    std::vector<RecentEntry> out;
    std::ifstream f(file());
    if (!f) return out;
    const std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    const auto root = json::Value::parse(content);
    for (size_t i = 0; i < root.size(); ++i) {
        const auto& v = root[i];
        RecentEntry e;
        e.anime = anime_from_json(v["anime"]);
        if (e.anime.id.empty() || e.anime.provider.empty()) continue;
        e.episode = v["episode"].get_str();
        e.position = v["position"].get_double();
        e.duration = v["duration"].get_double();
        e.total = v["total"].get_int();
        e.finished = v["finished"].get_bool();
        e.updated = static_cast<long long>(v["updated"].get_double());
        if (v.contains("next")) e.next = anime_from_json(v["next"]);
        e.next_dismissed = v["next_dismissed"].get_bool();
        e.next_checked = static_cast<long long>(v["next_checked"].get_double());
        out.push_back(std::move(e));
    }
    return out;
}

void store(const std::vector<RecentEntry>& list) {
    json::Value root;
    root.type = json::Type::Array;
    for (const auto& e : list) {
        json::Value v;
        v["anime"] = anime_to_json(e.anime);
        v["episode"] = e.episode;
        v["position"] = e.position;
        v["duration"] = e.duration;
        v["total"] = e.total;
        v["finished"] = e.finished;
        v["updated"] = static_cast<double>(e.updated);
        if (!e.next.id.empty()) v["next"] = anime_to_json(e.next);
        v["next_dismissed"] = e.next_dismissed;
        v["next_checked"] = static_cast<double>(e.next_checked);
        root.push_back(v);
    }
    const std::string path = file(), tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::trunc);
        out << root.dump(2);
        if (!out) return;
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
}

long long now() {
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

bool same(const RecentEntry& e, const std::string& provider, const std::string& id) {
    return e.anime.provider == provider && e.anime.id == id;
}

} // namespace

std::vector<RecentEntry> RecentManager::list() {
    std::lock_guard lock(g_mutex);
    return load();
}

void RecentManager::touch(RecentEntry entry) {
    if (entry.anime.id.empty() || entry.anime.provider.empty()) return;
    std::lock_guard lock(g_mutex);
    if (entry.updated == 0) entry.updated = now();
    auto list = load();
    for (const auto& e : list) { // what was learned about the next season stays
        if (!same(e, entry.anime.provider, entry.anime.id) || !entry.next.id.empty()) continue;
        entry.next = e.next;
        entry.next_dismissed = e.next_dismissed;
        entry.next_checked = e.next_checked;
    }
    std::erase_if(list, [&](const RecentEntry& e) { return same(e, entry.anime.provider, entry.anime.id); });
    list.push_back(std::move(entry));
    std::stable_sort(list.begin(), list.end(),
                     [](const RecentEntry& a, const RecentEntry& b) { return a.updated > b.updated; });
    if (list.size() > MAX_ENTRIES) list.resize(MAX_ENTRIES);
    store(list);
}

bool RecentManager::contains(const std::string& provider, const std::string& anime_id) {
    std::lock_guard lock(g_mutex);
    const auto list = load();
    return std::any_of(list.begin(), list.end(), [&](const RecentEntry& e) { return same(e, provider, anime_id); });
}

void RecentManager::set_next(const std::string& provider, const std::string& anime_id, const Anime& next) {
    std::lock_guard lock(g_mutex);
    auto list = load();
    for (auto& e : list) {
        if (!same(e, provider, anime_id)) continue;
        e.next = next;
        e.next_checked = now();
        store(list);
        return;
    }
}

void RecentManager::dismiss_next(const std::string& provider, const std::string& anime_id) {
    std::lock_guard lock(g_mutex);
    auto list = load();
    for (auto& e : list) {
        if (!same(e, provider, anime_id)) continue;
        e.next_dismissed = true;
        store(list);
        return;
    }
}

void RecentManager::remove(const std::string& provider, const std::string& anime_id) {
    std::lock_guard lock(g_mutex);
    auto list = load();
    if (std::erase_if(list, [&](const RecentEntry& e) { return same(e, provider, anime_id); }) > 0) store(list);
}

} // namespace anime
