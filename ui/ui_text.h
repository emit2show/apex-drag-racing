#pragma once

#include <raylib.h>
#include <string>

namespace drag {

// Draws text that never leaves its box: shrinks a little first, then trims with an ellipsis.
inline void DrawTextFit(const std::string& text, float x, float y, int size, float max_w, Color col, int min_size = 11) {
    int fs = size;
    while (fs > min_size && MeasureText(text.c_str(), fs) > max_w) --fs;
    std::string t = text;
    while (t.size() > 4 && MeasureText(t.c_str(), fs) > max_w) {
        size_t cut = t.size() - 1;
        while (cut > 0 && (static_cast<unsigned char>(t[cut]) & 0xC0u) == 0x80u) --cut;  // keep UTF-8 characters whole
        t = t.substr(0, cut);
        std::string probe = t + "...";
        if (MeasureText(probe.c_str(), fs) <= max_w) {
            t = probe;
            break;
        }
    }
    DrawText(t.c_str(), static_cast<int>(x), static_cast<int>(y + (size - fs) * 0.5f), fs, col);
}

inline void DrawTextCentered(const std::string& text, float cx, float y, int size, float max_w, Color col) {
    int fs = size;
    while (fs > 11 && MeasureText(text.c_str(), fs) > max_w) --fs;
    DrawText(text.c_str(), static_cast<int>(cx - MeasureText(text.c_str(), fs) * 0.5f), static_cast<int>(y + (size - fs) * 0.5f), fs, col);
}

inline std::string FormatMoney(long long v) {
    std::string s = std::to_string(v < 0 ? -v : v);
    for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<size_t>(i), " ");
    return (v < 0 ? "-$" : "$") + s;
}

}  // namespace drag
