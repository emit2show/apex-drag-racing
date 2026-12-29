#include "icon_art.h"

#include <algorithm>

namespace drag {

namespace {

Texture2D g_atlas{};
IconSheet g_sheet;
Texture2D g_brand_atlas{};
BrandSheet g_brand_sheet;

}  // namespace

void SetIconAtlas(Texture2D atlas, const IconSheet& sheet) {
    g_atlas = atlas;
    g_sheet = sheet;
    GenTextureMipmaps(&g_atlas);
    SetTextureFilter(g_atlas, TEXTURE_FILTER_TRILINEAR);
    SetTextureWrap(g_atlas, TEXTURE_WRAP_CLAMP);
}

void UnloadIconArt() {
    if (g_atlas.id == 0) return;
    UnloadTexture(g_atlas);
    g_atlas = Texture2D{};
}

void DrawIconArt(const std::string& name, Rectangle box, Color tint) {
    const auto it = g_sheet.index.find(name);
    if (g_atlas.id == 0 || it == g_sheet.index.end()) return;
    const float cell = static_cast<float>(g_sheet.cell);
    const Rectangle src{static_cast<float>(it->second % g_sheet.columns) * cell + 0.5f, static_cast<float>(it->second / g_sheet.columns) * cell + 0.5f, cell - 1.0f, cell - 1.0f};
    const float s = std::min(box.width, box.height);
    DrawTexturePro(g_atlas, src, Rectangle{box.x + (box.width - s) * 0.5f, box.y + (box.height - s) * 0.5f, s, s}, Vector2{0.0f, 0.0f}, 0.0f, tint);
}

void SetBrandAtlas(Texture2D atlas, const BrandSheet& sheet) {
    g_brand_atlas = atlas;
    g_brand_sheet = sheet;
    GenTextureMipmaps(&g_brand_atlas);
    SetTextureFilter(g_brand_atlas, TEXTURE_FILTER_TRILINEAR);
    SetTextureWrap(g_brand_atlas, TEXTURE_WRAP_CLAMP);
}

void UnloadBrandArt() {
    if (g_brand_atlas.id == 0) return;
    UnloadTexture(g_brand_atlas);
    g_brand_atlas = Texture2D{};
}

bool HasBrandArt(const std::string& brand) {
    return g_brand_atlas.id != 0 && g_brand_sheet.index.count(brand) > 0;
}

void DrawBrandArt(const std::string& brand, Rectangle box, Color tint) {
    const auto it = g_brand_sheet.index.find(brand);
    if (g_brand_atlas.id == 0 || it == g_brand_sheet.index.end()) return;
    const float cw = static_cast<float>(g_brand_sheet.cell_w);
    const float ch = static_cast<float>(g_brand_sheet.cell_h);
    const Rectangle src{
        static_cast<float>(it->second % g_brand_sheet.columns) * cw + 0.5f,
        static_cast<float>(it->second / g_brand_sheet.columns) * ch + 0.5f,
        cw - 1.0f,
        ch - 1.0f
    };
    const float scale = std::min(box.width / cw, box.height / ch);
    const float dw = cw * scale;
    const float dh = ch * scale;
    DrawTexturePro(g_brand_atlas, src, Rectangle{box.x + (box.width - dw) * 0.5f, box.y + (box.height - dh) * 0.5f, dw, dh}, Vector2{0.0f, 0.0f}, 0.0f, tint);
}

}  // namespace drag
