#pragma once

#include <raylib.h>
#include <string>

namespace drag {

struct LanguageInfo {
    const char* code;
    const char* native_name;
    const char* subtitle;
};

inline constexpr int kLanguageCount = 6;
inline constexpr LanguageInfo kLanguages[kLanguageCount] = {
    {"pt_pt", "PORTUGUÊS (PT)", "Portugal"},
    {"pt_br", "PORTUGUÊS (BR)", "Brasil"},
    {"en",    "ENGLISH",         "United Kingdom / USA"},
    {"es",    "ESPAÑOL",         "España / LATAM"},
    {"fr",    "FRANÇAIS",        "France"},
    {"de",    "DEUTSCH",         "Deutschland"},
};

namespace Loc {

// Loads translation dictionary from data/lang/<code>.json (pt_pt is native, zero overhead)
void Load(const std::string& code);
const std::string& CurrentCode();
int CurrentIndex();
const char* CurrentName();
bool IsNative();

// Translates a PT-PT UI string into the active language (cached, safe for 60 FPS)
const std::string& Tr(const std::string& pt);
const char* TrC(const char* pt);

// Renders a crisp animated waving country flag (0=PT, 1=BR, 2=EN/UK, 3=ES, 4=FR, 5=DE)
void DrawAnimatedFlag(int lang_idx, Rectangle bounds, float time, bool highlighted = false);

}  // namespace Loc

}  // namespace drag
