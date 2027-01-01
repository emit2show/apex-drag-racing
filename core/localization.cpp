#include "localization.h"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <utility>
#include <vector>

namespace drag::Loc {

namespace {

std::string g_code = "pt_pt";
int g_idx = 0;
std::unordered_map<std::string, std::string> g_exact;
std::vector<std::pair<std::string, std::string>> g_phrases;
std::unordered_map<std::string, std::string> g_cache;

std::string LoadLangJson(const std::string& rel) {
#ifdef __ANDROID__
    // On Android, assets live inside the APK: FileExists() returns false for APK assets, so use LoadFileText directly
    for (const std::string& cand : {std::string("data/") + rel, rel}) {
        char* txt = LoadFileText(cand.c_str());
        if (txt != nullptr) {
            std::string out(txt);
            UnloadFileText(txt);
            if (!out.empty()) return out;
        }
    }
    return {};
#else
    std::vector<std::string> candidates;
#ifdef __SWITCH__
    candidates.push_back("romfs:/data/" + rel);
    candidates.push_back("romfs:/" + rel);
#endif
    candidates.push_back("data/" + rel);
    candidates.push_back("../data/" + rel);
    candidates.push_back("../../data/" + rel);
    const char* app_dir = GetApplicationDirectory();
    if (app_dir != nullptr && app_dir[0] != '\0') {
        const std::string base(app_dir);
        candidates.push_back(base + "data/" + rel);
        candidates.push_back(base + "../data/" + rel);
    }
    candidates.push_back(rel);
    for (const std::string& path : candidates) {
        std::ifstream f(path);
        if (!f.is_open()) continue;
        std::ostringstream ss;
        ss << f.rdbuf();
        std::string out = ss.str();
        if (!out.empty()) return out;
    }
    return {};
#endif
}

Color ShadeColor(Color c, float k) {
    auto ch = [k](unsigned char v) {
        return static_cast<unsigned char>(std::clamp(static_cast<float>(v) * k, 0.0f, 255.0f));
    };
    return Color{ch(c.r), ch(c.g), ch(c.b), c.a};
}

// Samples the crisp procedural color of flag `lang_idx` at normalized coordinates u, v in [0, 1]
Color SampleFlag(int lang_idx, float u, float v) {
    switch (lang_idx) {
        case 0: {
            // Portugal: green (left 40%) + red (right 60%) + golden armillary sphere & shield
            const Color green{0, 102, 51, 255};
            const Color red{218, 36, 36, 255};
            const Color gold{250, 206, 38, 255};
            const Color white{244, 246, 250, 255};
            const Color blue{24, 72, 168, 255};
            const float cx = 0.40f, cy = 0.50f;
            const float dx = (u - cx) * 1.55f;
            const float dy = (v - cy);
            const float dist = std::sqrt(dx * dx + dy * dy);
            if (dist < 0.14f) {
                if (std::abs(dx) < 0.055f && std::abs(dy) < 0.075f) {
                    return (std::abs(dx) < 0.018f || std::abs(dy) < 0.022f) ? blue : white;
                }
                return red;
            }
            if (dist < 0.22f) {
                // Armillary rings
                if (dist > 0.185f || std::abs(dy) < 0.022f || std::abs(dx) < 0.022f || std::abs(dx - dy) < 0.022f) return gold;
            }
            return u < 0.40f ? green : red;
        }
        case 1: {
            // Brazil: green field, yellow diamond, royal blue globe + white equatorial band
            const Color green{0, 156, 59, 255};
            const Color yellow{255, 223, 0, 255};
            const Color blue{0, 39, 118, 255};
            const Color white{244, 248, 252, 255};
            const float dx = (u - 0.50f) * 1.50f;
            const float dy = (v - 0.50f);
            const float dist = std::sqrt(dx * dx + dy * dy);
            if (dist < 0.20f) {
                const float band = dy + 0.05f * dx * dx - 0.03f * dx;
                if (std::abs(band) < 0.028f) return white;
                return blue;
            }
            if (std::abs(u - 0.50f) / 0.36f + std::abs(v - 0.50f) / 0.38f < 1.0f) return yellow;
            return green;
        }
        case 2: {
            // United Kingdom (Union Jack)
            const Color navy{1, 33, 105, 255};
            const Color white{245, 247, 252, 255};
            const Color red{200, 16, 46, 255};
            const float ax = std::abs(u - 0.50f);
            const float ay = std::abs(v - 0.50f);
            if (ax < 0.065f || ay < 0.10f) return red;
            if (ax < 0.105f || ay < 0.165f) return white;
            const float d1 = std::abs((u - 0.50f) - (v - 0.50f));
            const float d2 = std::abs((u - 0.50f) + (v - 0.50f));
            const float dm = std::min(d1, d2);
            if (dm < 0.042f) return red;
            if (dm < 0.095f) return white;
            return navy;
        }
        case 3: {
            // Spain: red / gold / red (1:2:1) + coat of arms emblem
            const Color red{198, 22, 32, 255};
            const Color gold{250, 196, 18, 255};
            const Color crest{156, 32, 42, 255};
            if (v < 0.25f || v > 0.75f) return red;
            const float dx = (u - 0.31f) * 1.45f;
            const float dy = (v - 0.50f);
            if (std::abs(dx) < 0.11f && std::abs(dy) < 0.15f) {
                return (std::abs(dx) < 0.045f && dy > -0.04f && dy < 0.06f) ? Color{28, 86, 186, 255} : crest;
            }
            return gold;
        }
        case 4: {
            // France: vertical blue / white / red
            if (u < 0.333f) return Color{0, 62, 165, 255};
            if (u < 0.666f) return Color{245, 247, 252, 255};
            return Color{226, 32, 46, 255};
        }
        case 5: {
            // Germany: horizontal black / red / gold
            if (v < 0.333f) return Color{18, 20, 24, 255};
            if (v < 0.666f) return Color{216, 28, 28, 255};
            return Color{252, 204, 18, 255};
        }
        default:
            return GRAY;
    }
}

}  // namespace

void Load(const std::string& code) {
    g_exact.clear();
    g_phrases.clear();
    g_cache.clear();

    g_code = "pt_pt";
    g_idx = 0;
    for (int i = 0; i < kLanguageCount; ++i) {
        if (code == kLanguages[i].code) {
            g_code = kLanguages[i].code;
            g_idx = i;
            break;
        }
    }
    if (g_idx == 0) return;  // PT-PT is native

    const std::string raw = LoadLangJson("lang/" + g_code + ".json");
    if (raw.empty()) return;
    try {
        const auto j = nlohmann::json::parse(raw);
        if (j.contains("exact") && j["exact"].is_object()) {
            for (auto it = j["exact"].begin(); it != j["exact"].end(); ++it) {
                if (it.value().is_string()) g_exact[it.key()] = it.value().get<std::string>();
            }
        }
        if (j.contains("phrases") && j["phrases"].is_object()) {
            for (auto it = j["phrases"].begin(); it != j["phrases"].end(); ++it) {
                if (it.value().is_string()) g_phrases.emplace_back(it.key(), it.value().get<std::string>());
            }
            // Longest phrases first so specific matches win over shorter substrings
            std::sort(g_phrases.begin(), g_phrases.end(),
                      [](const auto& a, const auto& b) { return a.first.size() > b.first.size(); });
        }
    } catch (...) {
        // Fallback safely to PT-PT if JSON is malformed
    }
}

const std::string& CurrentCode() { return g_code; }
int CurrentIndex() { return g_idx; }
const char* CurrentName() { return kLanguages[g_idx].native_name; }
bool IsNative() { return g_idx == 0; }

const std::string& Tr(const std::string& pt) {
    if (g_idx == 0 || pt.empty()) return pt;
    const auto exact_it = g_exact.find(pt);
    if (exact_it != g_exact.end()) return exact_it->second;
    const auto cached_it = g_cache.find(pt);
    if (cached_it != g_cache.end()) return cached_it->second;

    std::string out = pt;
    for (const auto& kv : g_phrases) {
        size_t pos = 0;
        while ((pos = out.find(kv.first, pos)) != std::string::npos) {
            out.replace(pos, kv.first.size(), kv.second);
            pos += kv.second.size();
        }
    }
    if (g_cache.size() >= 2048) g_cache.clear();
    return g_cache.emplace(pt, std::move(out)).first->second;
}

const char* TrC(const char* pt) {
    if (pt == nullptr || g_idx == 0 || pt[0] == '\0') return pt != nullptr ? pt : "";
    return Tr(std::string(pt)).c_str();
}

void DrawAnimatedFlag(int lang_idx, Rectangle bounds, float time, bool highlighted) {
    constexpr int kCols = 22;
    constexpr int kRows = 12;
    const float cw = bounds.width / static_cast<float>(kCols);
    const float ch = bounds.height / static_cast<float>(kRows);
    const float amp = bounds.height * (highlighted ? 0.075f : 0.052f);
    const float speed = highlighted ? 5.6f : 3.8f;

    // Subtle flagpole shadow on left edge
    DrawRectangleRec(Rectangle{bounds.x - 4.0f, bounds.y - 3.0f, 4.0f, bounds.height + 6.0f}, Color{168, 178, 198, 220});

    for (int ix = 0; ix < kCols; ++ix) {
        const float u0 = static_cast<float>(ix) / static_cast<float>(kCols);
        const float u_mid = (static_cast<float>(ix) + 0.5f) / static_cast<float>(kCols);
        // Wave amplitude grows from flagpole (left=0) toward free tip (right=1)
        const float wave = std::sin(time * speed - u0 * 5.8f + static_cast<float>(lang_idx) * 0.9f);
        const float slope = std::cos(time * speed - u0 * 5.8f + static_cast<float>(lang_idx) * 0.9f);
        const float dy = wave * amp * (0.15f + 0.85f * u0);
        const float shade = 0.86f + 0.19f * slope * (0.25f + 0.75f * u0) + (highlighted ? 0.05f : 0.0f);
        const float x = bounds.x + static_cast<float>(ix) * cw;

        for (int iy = 0; iy < kRows; ++iy) {
            const float v_mid = (static_cast<float>(iy) + 0.5f) / static_cast<float>(kRows);
            const Color c = ShadeColor(SampleFlag(lang_idx, u_mid, v_mid), shade);
            DrawRectangleRec(Rectangle{x, bounds.y + static_cast<float>(iy) * ch + dy, cw + 0.8f, ch + 0.8f}, c);
        }
    }
}

}  // namespace drag::Loc
