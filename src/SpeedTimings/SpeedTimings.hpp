#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

// Custom portal timings: at a given second of the song the generator places a chosen portal.
//
// Format: a list of "<time> <portal>" pairs separated by commas, semicolons or new lines.
//   <time>   seconds of song time ("12.5", "12.345") or minutes:seconds ("1:05.25")
//   <portal> speed: 0.5x / 1x / 2x / 3x / 4x (also: slow, normal, x0.5, 0.5, 1, 2, 3, 4)
//            gamemode: cube, ship, ball, ufo, wave, robot, spider, swing
//            gravity: gravity-normal, gravity-flip
//            size: size-normal, mini
// Example: "0 1x, 0:12.5 2x, 12.5 ship, 0:30 3x, 31 gravity-flip, 1:02 0.5x"
//
// Older versions only knew speed portals, those strings parse unchanged.
// This header has no Geode dependencies so it can be unit tested on its own.
namespace speed_timings {

enum class Category { SPEED, GAMEMODE, GRAVITY, SIZE };

struct PortalInfo {
    int objectId;
    const char* token;  // how it is written in the setting
    const char* label;  // short name for the UI
    Category category;
};

// every portal that can be timed, in the order they are shown in the popup
inline const std::vector<PortalInfo>& allPortals() {
    static const std::vector<PortalInfo> portals = {
        {200, "0.5x", "0.5x", Category::SPEED},
        {201, "1x", "1x", Category::SPEED},
        {202, "2x", "2x", Category::SPEED},
        {203, "3x", "3x", Category::SPEED},
        {1334, "4x", "4x", Category::SPEED},
        {10, "gravity-normal", "Gravity down", Category::GRAVITY},
        {11, "gravity-flip", "Gravity up", Category::GRAVITY},
        {99, "size-normal", "Normal size", Category::SIZE},
        {101, "mini", "Mini", Category::SIZE},
        {12, "cube", "Cube", Category::GAMEMODE},
        {13, "ship", "Ship", Category::GAMEMODE},
        {47, "ball", "Ball", Category::GAMEMODE},
        {111, "ufo", "UFO", Category::GAMEMODE},
        {660, "wave", "Wave", Category::GAMEMODE},
        {745, "robot", "Robot", Category::GAMEMODE},
        {1331, "spider", "Spider", Category::GAMEMODE},
        {1933, "swing", "Swing", Category::GAMEMODE},
    };
    return portals;
}

inline const PortalInfo* portalById(int objectId) {
    for (auto& p : allPortals()) {
        if (p.objectId == objectId) return &p;
    }
    return nullptr;
}

struct Timing {
    float time = 0.f;      // seconds of song time
    int objectId = 201;    // portal object id, see allPortals()
};

struct ParseResult {
    std::vector<Timing> timings;     // sorted by time
    std::vector<std::string> errors; // entries that could not be parsed
};

inline std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) a++;
    while (b > a && std::isspace((unsigned char)s[b - 1])) b--;
    return s.substr(a, b - a);
}

inline std::string lower(std::string s) {
    for (auto& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

// parses a non-negative, finite decimal number
inline bool parseNumber(const std::string& s, float& out) {
    if (s.empty()) return false;
    char* end = nullptr;
    out = std::strtof(s.c_str(), &end);
    return end && *end == '\0' && std::isfinite(out) && out >= 0.f;
}

inline bool parseTime(const std::string& s, float& out) {
    auto colon = s.find(':');
    if (colon == std::string::npos) return parseNumber(s, out);
    float minutes, seconds;
    if (!parseNumber(s.substr(0, colon), minutes)) return false;
    if (!parseNumber(s.substr(colon + 1), seconds)) return false;
    out = minutes * 60.f + seconds;
    return true;
}

// returns the portal object id, or -1
inline int parsePortal(std::string s) {
    s = lower(trim(s));
    for (auto& p : allPortals()) {
        if (s == p.token) return p.objectId;
    }
    // aliases
    if (s == "slow" || s == "half") return 200;
    if (s == "normal") return 201;
    if (s == "gravity-down" || s == "normal-gravity") return 10;
    if (s == "gravity-up" || s == "gravity-reverse" || s == "flip") return 11;
    if (s == "normal-size" || s == "big") return 99;
    if (s == "bird") return 111;
    if (s == "dart") return 660;

    if (!s.empty() && s.front() == 'x') s.erase(0, 1);
    if (!s.empty() && s.back() == 'x') s.pop_back();
    float v;
    if (!parseNumber(s, v)) return -1;
    if (v == 0.5f) return 200;
    if (v == 1.f) return 201;
    if (v == 2.f) return 202;
    if (v == 3.f) return 203;
    if (v == 4.f) return 1334;
    return -1;
}

inline void sortTimings(std::vector<Timing>& timings) {
    std::stable_sort(timings.begin(), timings.end(),
                     [](const Timing& a, const Timing& b) { return a.time < b.time; });
}

inline ParseResult parse(const std::string& input) {
    ParseResult result;
    std::string entry;
    auto flush = [&]() {
        auto e = trim(entry);
        entry.clear();
        if (e.empty()) return;

        // split on whitespace or '=' between time and portal
        std::string normalized = e;
        std::replace(normalized.begin(), normalized.end(), '=', ' ');
        auto sep = normalized.find_first_of(" \t");
        Timing t;
        if (sep == std::string::npos || !parseTime(trim(normalized.substr(0, sep)), t.time)) {
            result.errors.push_back(e);
            return;
        }
        t.objectId = parsePortal(normalized.substr(sep + 1));
        if (t.objectId < 0) {
            result.errors.push_back(e);
            return;
        }
        result.timings.push_back(t);
    };
    for (char c : input) {
        if (c == ',' || c == ';' || c == '\n' || c == '|') flush();
        else entry += c;
    }
    flush();

    sortTimings(result.timings);
    return result;
}

inline const char* toString(int objectId) {
    if (auto p = portalById(objectId)) return p->token;
    return "?";
}

inline const char* labelFor(int objectId) {
    if (auto p = portalById(objectId)) return p->label;
    return "?";
}

// formats seconds with millisecond precision, without trailing zeros: 15 -> "15", 12.5 -> "12.5"
inline std::string formatTime(float time) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.3f", time);
    std::string out = buf;
    while (!out.empty() && out.back() == '0') out.pop_back();
    if (!out.empty() && out.back() == '.') out.pop_back();
    return out;
}

// "m:ss.mmm"
inline std::string formatClock(float time) {
    if (!std::isfinite(time) || time < 0.f) time = 0.f;
    long long total = (long long)std::llround((double)time * 1000.0);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%lld:%02lld.%03lld", total / 60000, (total / 1000) % 60,
                  total % 1000);
    return buf;
}

// inverse of parse()
inline std::string serialize(const std::vector<Timing>& timings) {
    std::string out;
    for (auto& t : timings) {
        if (!out.empty()) out += ", ";
        out += formatTime(t.time);
        out += " ";
        out += toString(t.objectId);
    }
    return out;
}

// two timings are the same entry if they change the same thing at the same millisecond
inline bool sameSlot(const Timing& a, const Timing& b) {
    auto pa = portalById(a.objectId);
    auto pb = portalById(b.objectId);
    if (!pa || !pb || pa->category != pb->category) return false;
    return std::abs(a.time - b.time) < .0005f;
}

}  // namespace speed_timings
