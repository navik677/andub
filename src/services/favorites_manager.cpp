#include "favorites_manager.hpp"
#include "../models/anime_json.hpp"
#include "../utils/json.hpp"
#include "../utils/paths.hpp"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>

namespace anime {

namespace {

std::mutex g_mutex;

std::string file() { return paths::config_file("favorites.json"); }

std::vector<SavedTitle> load() {
    std::vector<SavedTitle> out;
    std::ifstream f(file());
    if (!f) return out;
    const std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    const auto root = json::Value::parse(content);
    for (size_t i = 0; i < root.size(); ++i) {
        const auto& v = root[i];
        SavedTitle t;
        t.anime = anime_from_json(v);
        if (t.anime.id.empty()) continue;
        // Up to 2.7.0 there was only one list
        t.list = v["list"].get_str("favorite");
        t.seen = v["seen"].get_int();
        t.latest = v["latest"].get_int();
        t.checked = static_cast<long long>(v["checked"].get_double());
        out.push_back(std::move(t));
    }
    return out;
}

void store(const std::vector<SavedTitle>& list) {
    json::Value root;
    root.type = json::Type::Array;
    for (const auto& t : list) {
        json::Value v = anime_to_json(t.anime);
        v["list"] = t.list;
        v["seen"] = t.seen;
        v["latest"] = t.latest;
        v["checked"] = static_cast<double>(t.checked);
        root.push_back(v);
    }
    // Through a temp file: a crash mid-write must not wipe the lists
    const std::string path = file(), tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::trunc);
        out << root.dump(2);
        if (!out) return;
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
}

auto find(std::vector<SavedTitle>& list, const std::string& provider, const std::string& id) {
    return std::find_if(list.begin(), list.end(),
                        [&](const SavedTitle& t) { return t.anime.provider == provider && t.anime.id == id; });
}

} // namespace

std::vector<SavedTitle> FavoritesManager::entries() {
    std::lock_guard lock(g_mutex);
    return load();
}

std::string FavoritesManager::list_of(const std::string& provider, const std::string& anime_id) {
    std::lock_guard lock(g_mutex);
    auto list = load();
    const auto it = find(list, provider, anime_id);
    return it != list.end() ? it->list : std::string();
}

void FavoritesManager::set_list(const Anime& anime, const std::string& name) {
    std::lock_guard lock(g_mutex);
    auto list = load();
    const auto it = find(list, anime.provider, anime.id);
    if (name.empty()) {
        if (it == list.end()) return;
        list.erase(it);
    } else if (it != list.end()) {
        it->list = name;
    } else {
        SavedTitle t;
        t.anime = anime;
        t.list = name;
        list.insert(list.begin(), std::move(t));
    }
    store(list);
}

int FavoritesManager::record_count(const std::string& provider, const std::string& anime_id, int count) {
    if (count <= 0) return 0;
    std::lock_guard lock(g_mutex);
    auto list = load();
    const auto it = find(list, provider, anime_id);
    if (it == list.end()) return 0;
    const int before = it->latest;
    it->checked = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    // A site that hiccups may list fewer episodes for a while: not news
    it->latest = std::max(before, count);
    if (it->seen <= 0) it->seen = it->latest;
    store(list);
    return before > 0 ? it->latest - before : 0;
}

bool FavoritesManager::mark_seen(const std::string& provider, const std::string& anime_id, int count) {
    if (count <= 0) return false;
    std::lock_guard lock(g_mutex);
    auto list = load();
    const auto it = find(list, provider, anime_id);
    if (it == list.end() || (it->seen == count && it->latest == count)) return false;
    it->seen = it->latest = count;
    store(list);
    return true;
}

} // namespace anime
