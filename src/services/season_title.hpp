#pragma once

// Which season a title names, in the spellings the sites use, and which of a
// list of titles continues it. Deliberately strict: a wrong suggestion is
// worse than none.

#include <QRegularExpression>
#include <QString>
#include <algorithm>
#include <cstdlib>
#include <string>
#include <tuple>
#include <vector>
#include "../models/anime.hpp"

namespace anime {

struct SeasonTitle {
    QString query;   // the title without season marks, as written
    QString base;    // the same folded for comparing
    int season = 1;
    int part = 1;
};

namespace detail {

inline QRegularExpression season_re(const char* pattern) {
    return QRegularExpression(QString::fromUtf8(pattern), QRegularExpression::CaseInsensitiveOption |
                                                              QRegularExpression::UseUnicodePropertiesOption);
}

inline int season_number(const QString& raw) {
    bool ok = false;
    const int n = raw.toInt(&ok);
    if (ok) return n;
    const QString s = raw.toLower();
    static const QStringList roman = {"", "i", "ii", "iii", "iv", "v", "vi", "vii", "viii"};
    if (const auto i = roman.indexOf(s); i > 0) return static_cast<int>(i);
    static const std::vector<std::pair<QString, int>> words = {
        {"перв", 1}, {"перш", 1}, {"втор", 2}, {"друг", 2}, {"трет", 3}, {"четв", 4},
        {"пят", 5},  {"п'ят", 5}, {"п’ят", 5}, {"шест", 6}, {"шост", 6}, {"седьм", 7}, {"сьом", 7},
        {"восьм", 8}, {"first", 1}, {"second", 2}, {"third", 3}, {"fourth", 4}, {"fifth", 5},
    };
    for (const auto& [w, v] : words) {
        if (s.startsWith(w)) return v;
    }
    return 0;
}

} // namespace detail

inline SeasonTitle parse_season_title(const std::string& title) {
    using detail::season_re;
    SeasonTitle out;
    QString t = QString::fromStdString(title);
    auto take = [&t](const QRegularExpression& re, int& value) {
        const auto m = re.match(t);
        if (!m.hasMatch()) return false;
        const int n = detail::season_number(m.captured(1));
        if (n <= 0 || n > 30) return false;
        value = n;
        t.replace(m.capturedStart(), m.capturedLength(), QStringLiteral(" "));
        return true;
    };

    // "[1-12 из 12]" and the like say nothing about the season; "[ТВ-2]" does
    static const auto counts = season_re(R"(\[\s*(?:\d[^\]]*|анонс)\])");
    t.remove(counts);

    static const auto part_after = season_re(R"([,.:]?\s*\(?\b(?:часть|частина|part|cour)\s+(\d{1,2}|[ivx]+|\p{L}+)\b\)?)");
    static const auto part_before = season_re(R"([,.:]?\s*\(?\b(\d{1,2}|втор\p{L}+|друг\p{L}+|трет\p{L}+)(?:-?(?:я|а))?\s+(?:часть|частина)\b\)?)");
    take(part_after, out.part) || take(part_before, out.part);

    static const std::vector<QRegularExpression> seasons = {
        season_re(R"([\[(]?\b(?:тв|tv)\s*-?\s*(\d{1,2})\b[\])]?)"),
        season_re(R"([,.:]?\s*[\[(]?\b(\d{1,2})(?:\s*-?\s*(?:й|ий|st|nd|rd|th))?\s+(?:сезон|season)\b[\])]?)"),
        season_re(R"([,.:]?\s*[\[(]?\b(перв\p{L}+|перш\p{L}+|втор\p{L}+|друг\p{L}+|трет\p{L}+|четв\p{L}+|п['’]?ят\p{L}+|шест\p{L}+|шост\p{L}+|седьм\p{L}+|сьом\p{L}+|восьм\p{L}+|first|second|third|fourth|fifth)\s+(?:сезон|season)\b[\])]?)"),
        season_re(R"([,.:]?\s*[\[(]?\b(?:сезон|season)\s+(\d{1,2}|[ivx]+)\b[\])]?)"),
        season_re(R"(\bS(\d{1,2})\b\s*$)"),
    };
    bool found = false;
    for (const auto& re : seasons) {
        if ((found = take(re, out.season))) break;
    }
    if (!found) {
        // "Аой Ашито 2", "Overlord IV": a bare number only at the very end
        static const auto tail = season_re(R"((?<=[\p{L}!?»")]) +([2-9]|II|III|IV|VI|VII|VIII)[\s.,:\])]*$)");
        take(tail, out.season);
    }

    static const auto edge = season_re(R"(^[\s.,:;/\-–—\[\]]+|[\s.,:;/\-–—\[(]+$)");
    out.query = t.remove(edge).simplified();
    QString b = out.query.toLower();
    b.replace(QChar(0x451), QChar(0x435)); // ё
    static const auto not_word = season_re(R"([^\p{L}\p{N}]+)");
    out.base = b.replace(not_word, QStringLiteral(" ")).simplified();
    return out;
}

// Candidates that are `current` itself on another site: same name, season and
// part, no contradiction in what else is known.
inline std::vector<int> pick_same_title(const Anime& current, const std::vector<Anime>& candidates) {
    struct Place {
        SeasonTitle ru, en;
        int season, part;
    };
    auto place = [](const Anime& a) {
        Place p{parse_season_title(a.title_ru), parse_season_title(a.title_en), 1, 1};
        p.season = std::max(p.ru.season, a.title_en.empty() ? 1 : p.en.season);
        p.part = std::max(p.ru.part, a.title_en.empty() ? 1 : p.en.part);
        return p;
    };
    const Place cur = place(current);
    std::vector<int> out;
    for (size_t i = 0; i < candidates.size(); ++i) {
        const Anime& c = candidates[i];
        if (c.kind != Kind::Unknown && current.kind != Kind::Unknown &&
            (c.kind == Kind::Movie) != (current.kind == Kind::Movie)) continue;
        if (c.year > 0 && current.year > 0 && std::abs(c.year - current.year) > 1) continue;
        const Place p = place(c);
        const bool same = (!cur.ru.base.isEmpty() && cur.ru.base == p.ru.base) ||
                          (cur.en.base.size() >= 4 && cur.en.base == p.en.base);
        if (same && p.season == cur.season && p.part == cur.part) out.push_back(static_cast<int>(i));
    }
    return out;
}

// The candidate that continues `current`: the next part of the same season,
// else the next season (its first part). Index or -1.
inline int pick_next_season(const Anime& current, const std::vector<Anime>& candidates) {
    struct Place {
        SeasonTitle ru, en;
        int season, part;
    };
    auto place = [](const Anime& a) {
        Place p{parse_season_title(a.title_ru), parse_season_title(a.title_en), 1, 1};
        // One of the two titles often omits the mark
        p.season = std::max(p.ru.season, a.title_en.empty() ? 1 : p.en.season);
        p.part = std::max(p.ru.part, a.title_en.empty() ? 1 : p.en.part);
        return p;
    };
    const Place cur = place(current);
    int best = -1;
    std::tuple<int, int> best_key{1000, 0};
    for (size_t i = 0; i < candidates.size(); ++i) {
        const Anime& c = candidates[i];
        if (c.id == current.id || c.kind == Kind::Movie || c.kind == Kind::OVA || c.kind == Kind::Special) continue;
        const Place p = place(c);
        const bool same = (!cur.ru.base.isEmpty() && cur.ru.base == p.ru.base) ||
                          (cur.en.base.size() >= 4 && cur.en.base == p.en.base);
        if (!same) continue;
        const bool next_part = p.season == cur.season && p.part == cur.part + 1;
        const bool next_season = p.season == cur.season + 1 && p.part == 1;
        if (!next_part && !next_season) continue;
        const std::tuple<int, int> key{p.season, p.part};
        if (key < best_key) {
            best = static_cast<int>(i);
            best_key = key;
        }
    }
    return best;
}

} // namespace anime
