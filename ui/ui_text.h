#pragma once

#include "../core/localization.h"
#include "ui_style.h"
#include <raylib.h>
#include <string>
#include <vector>

namespace drag {

// Draws text that never leaves its box: shrinks a little first, then trims with an ellipsis.
inline void DrawTextFit(const std::string& raw_text, float x, float y, int size, float max_w, Color col, int min_size = 11) {
    const std::string& text = Loc::Tr(raw_text);
    int fs = size;
    if (look::HasKeys(text)) {
        while (fs > min_size && look::TextWidth(text, fs) > max_w) --fs;
        look::Text(text, x, y + static_cast<float>(size - fs) * 0.5f, fs, col);
        return;
    }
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

inline void DrawTextCentered(const std::string& raw_text, float cx, float y, int size, float max_w, Color col) {
    const std::string& text = Loc::Tr(raw_text);
    int fs = size;
    while (fs > 11 && look::TextWidth(text, fs) > max_w) --fs;
    look::Text(text, cx - look::TextWidth(text, fs) * 0.5f, y + static_cast<float>(size - fs) * 0.5f, fs, col);
}

// Breaks the text at the spaces to fill a box, with a smaller letter if it would not fit. "\n" starts a new paragraph
inline void DrawTextWrapped(const std::string& raw_text, Rectangle box, int size, Color col, int min_size = 13) {
    const std::string& text = Loc::Tr(raw_text);
    for (int fs = size;; --fs) {
        const float line_h = static_cast<float>(fs) * 1.34f;
        std::vector<std::string> lines;
        float height = 0.0f;
        size_t at = 0;
        std::string line;
        auto flush = [&]() {
            lines.push_back(line);
            height += line.empty() ? line_h * 0.45f : line_h;
            line.clear();
        };
        while (at < text.size()) {
            size_t end = text.find_first_of(" \n", at);
            if (end == std::string::npos) end = text.size();
            const std::string word = text.substr(at, end - at);
            const std::string longer = line.empty() ? word : line + " " + word;
            if (!line.empty() && static_cast<float>(MeasureText(longer.c_str(), fs)) > box.width) {
                flush();
                line = word;
            } else {
                line = longer;
            }
            if (end < text.size() && text[end] == '\n') {
                flush();
                flush();
            }
            at = end + 1;
        }
        flush();
        if (height > box.height && fs > min_size) continue;
        float y = box.y;
        for (const std::string& l : lines) {
            if (!l.empty()) DrawText(l.c_str(), static_cast<int>(box.x), static_cast<int>(y), fs, col);
            y += l.empty() ? line_h * 0.45f : line_h;
        }
        return;
    }
}

inline std::string FormatMoney(long long v) {
    std::string s = std::to_string(v < 0 ? -v : v);
    for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<size_t>(i), " ");
    return (v < 0 ? "-$" : "$") + s;
}

}  // namespace drag
