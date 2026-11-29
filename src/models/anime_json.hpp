#pragma once

// Anime <-> JSON for the files that keep whole titles (favorites, recent).
// `meta` matters: several providers can't list episodes without it.

#include "anime.hpp"
#include "../utils/json.hpp"

namespace anime {

inline json::Value anime_to_json(const Anime& a) {
    json::Value v;
    v["id"] = a.id;
    v["title_ru"] = a.title_ru;
    v["title_en"] = a.title_en;
    v["year"] = a.year;
    v["provider"] = a.provider;
    v["poster_url"] = a.poster_url;
    v["description"] = a.description;
    v["status"] = a.status;
    v["rating"] = a.rating;
    v["age_rating"] = a.age_rating;
    v["kind"] = static_cast<int>(a.kind);
    v["airing"] = static_cast<int>(a.airing);
    v["season"] = static_cast<int>(a.season);
    v["age"] = a.age;
    v["score"] = a.score;
    json::Value genres;
    for (const auto& g : a.genres) genres.push_back(g);
    v["genres"] = genres;
    json::Value meta;
    for (const auto& [k, m] : a.meta) meta[k] = m;
    v["meta"] = meta;
    return v;
}

inline Anime anime_from_json(const json::Value& v) {
    Anime a;
    a.id = v["id"].get_str();
    a.title_ru = v["title_ru"].get_str();
    a.title_en = v["title_en"].get_str();
    a.year = v["year"].get_int();
    a.provider = v["provider"].get_str();
    a.poster_url = v["poster_url"].get_str();
    a.description = v["description"].get_str();
    a.status = v["status"].get_str();
    a.rating = v["rating"].get_str();
    a.age_rating = v["age_rating"].get_str();
    const auto in_range = [](int x, int max) { return x >= 0 && x <= max ? x : 0; };
    a.kind = static_cast<Kind>(in_range(v["kind"].get_int(), static_cast<int>(Kind::Special)));
    a.airing = static_cast<Airing>(in_range(v["airing"].get_int(), static_cast<int>(Airing::Announced)));
    a.season = static_cast<Season>(in_range(v["season"].get_int(), static_cast<int>(Season::Autumn)));
    a.age = v["age"].get_int(-1);
    a.score = v["score"].get_double(-1);
    const auto genres = v["genres"];
    for (size_t i = 0; i < genres.size(); ++i) a.genres.push_back(genres[i].get_str());
    const auto meta = v["meta"];
    if (meta.is_object()) {
        for (const auto& [k, m] : meta.obj_val) a.meta[k] = m.get_str();
    }
    return a;
}

} // namespace anime
