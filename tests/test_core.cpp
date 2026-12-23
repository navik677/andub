#undef NDEBUG // assert() must work in the Release build too
#include "utils/json.hpp"
#include "models/anime.hpp"
#include "models/episode.hpp"
#include "services/history_manager.hpp"
#include "services/favorites_manager.hpp"
#include <iostream>
#include <cassert>

int main() {
    std::cout << "Testing JSON parser...\n";
    std::string test_json = R"({
        "title": "Naruto",
        "cyrillic": "\u0410\u0442\u0430\u043a\u0430 \u0422\u0438\u0442\u0430\u043d\u0456\u0432",
        "year": 2002,
        "genres": ["Action", "Shounen"],
        "active": true,
        "rating": null
    })";

    auto root = anime::json::Value::parse(test_json);
    assert(root.is_object());
    assert(root["title"].get_str() == "Naruto");
    assert(root["cyrillic"].get_str() == "Атака Титанів");
    assert(root["year"].get_int() == 2002);
    assert(root["genres"].is_array());
    assert(root["genres"].size() == 2);
    assert(root["genres"][0].get_str() == "Action");
    assert(root["active"].get_bool() == true);
    assert(root["rating"].is_null());

    std::cout << "JSON parser test passed!\n";

    std::cout << "Testing FavoritesManager...\n";
    anime::Anime a;
    a.id = "test_123";
    a.title_ru = "Тестове аніме";
    a.provider = "anilibria";
    a.year = 2024;

    using FM = anime::FavoritesManager;
    FM::set_list(a, "favorite");
    bool added = FM::list_of("anilibria", "test_123") == "favorite";
    assert(added);
    FM::set_list(a, "watching");
    assert(FM::list_of("anilibria", "test_123") == "watching");
    // New episodes: the first count is the baseline, later ones are news once
    auto fresh = [] {
        for (const auto& t : FM::entries()) if (t.anime.id == "test_123") return t.fresh();
        return -1;
    };
    assert(FM::record_count("anilibria", "test_123", 10) == 0 && fresh() == 0);
    assert(FM::record_count("anilibria", "test_123", 11) == 1 && fresh() == 1);
    assert(FM::record_count("anilibria", "test_123", 11) == 0 && fresh() == 1);
    assert(FM::record_count("anilibria", "test_123", 3) == 0 && fresh() == 1);
    assert(FM::mark_seen("anilibria", "test_123", 11) && fresh() == 0);

    FM::set_list(a, "");
    bool removed = FM::list_of("anilibria", "test_123").empty();
    assert(removed);
    std::cout << "FavoritesManager test passed!\n";

    std::cout << "Testing HistoryManager...\n";
    anime::HistoryManager::mark_watched("anilibria", "999", "1");
    assert(anime::HistoryManager::is_watched("anilibria", "999", "1"));
    assert(!anime::HistoryManager::is_watched("anilibria", "999", "2"));
    {
        using HM = anime::HistoryManager;
        HM::reset_title("a", "1");
        HM::reset_title("b", "2");
        HM::mark_watched("a", "1", "1");
        HM::mark_watched("a", "1", "2");
        HM::save_progress("a", "1", "3", 300, 1400);
        HM::copy_title("a", "1", "b", "2", {"01", "2 серія", "2 серія", "3", "4"});
        const auto w = HM::get_watched_episodes("b", "2");
        assert((w == std::set<std::string>{"01", "2 серія"}));
        const auto p = HM::get_progress("b", "2");
        assert(p.size() == 1 && p.at("3").position == 300);
        HM::reset_title("a", "1");
        HM::reset_title("b", "2");
    }
    std::cout << "HistoryManager test passed!\n";

    std::cout << "\nAll core C++ components verified successfully!\n";
    return 0;
}
