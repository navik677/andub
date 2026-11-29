#include "favorites_manager.hpp"
#include "../models/anime_json.hpp"
#include "../utils/json.hpp"
#include "../utils/paths.hpp"
#include <fstream>
#include <filesystem>
#include <cstdlib>

namespace anime {

std::string FavoritesManager::get_file_path() {
    return paths::config_file("favorites.json");
}

std::vector<Anime> FavoritesManager::get_favorites() {
    std::string file_path = get_file_path();
    if (!std::filesystem::exists(file_path)) return {};

    std::ifstream f(file_path);
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    auto root = json::Value::parse(content);
    if (!root.is_array()) return {};

    std::vector<Anime> list;
    for (size_t i = 0; i < root.size(); ++i) {
        list.push_back(anime_from_json(root[i]));
    }
    return list;
}

bool FavoritesManager::is_favorite(const std::string& provider, const std::string& anime_id) {
    auto list = get_favorites();
    for (const auto& a : list) {
        if (a.provider == provider && a.id == anime_id) return true;
    }
    return false;
}

bool FavoritesManager::toggle_favorite(const Anime& anime) {
    auto list = get_favorites();
    bool found = false;
    for (auto it = list.begin(); it != list.end(); ++it) {
        if (it->provider == anime.provider && it->id == anime.id) {
            list.erase(it);
            found = true;
            break;
        }
    }

    if (!found) {
        list.insert(list.begin(), anime);
    }

    json::Value root;
    for (const auto& a : list) {
        root.push_back(anime_to_json(a));
    }

    std::ofstream out(get_file_path());
    out << root.dump(2);

    return !found;
}

} // namespace anime
