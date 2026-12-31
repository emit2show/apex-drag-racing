#include "icon_art.h"

#include <algorithm>

namespace drag {

namespace {

Texture2D g_atlas{};
IconSheet g_sheet;
Texture2D g_brand_atlas{};
BrandSheet g_brand_sheet;
Texture2D g_spoiler_atlas{};
SpoilerSheet g_spoiler_sheet;
Texture2D g_aero_atlas{};
SpoilerSheet g_aero_sheet;

const SpoilerItem* FindSheetItem(const SpoilerSheet& sheet, const std::string& group, int style) {
    const auto it = sheet.groups.find(group);
    if (it == sheet.groups.end()) return nullptr;
    for (const auto& s : it->second) {
        if (s.style == style) return &s;
    }
    return nullptr;
}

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

void SetSpoilerAtlas(Texture2D atlas, const SpoilerSheet& sheet) {
    g_spoiler_atlas = atlas;
    g_spoiler_sheet = sheet;
    GenTextureMipmaps(&g_spoiler_atlas);
    SetTextureFilter(g_spoiler_atlas, TEXTURE_FILTER_TRILINEAR);
    SetTextureWrap(g_spoiler_atlas, TEXTURE_WRAP_CLAMP);
}

void UnloadSpoilerArt() {
    if (g_spoiler_atlas.id == 0) return;
    UnloadTexture(g_spoiler_atlas);
    g_spoiler_atlas = Texture2D{};
}

bool HasSpoilerArt() { return g_spoiler_atlas.id != 0 && !g_spoiler_sheet.groups.empty(); }

bool DrawSpoilerArt(const std::string& group, int style, Vector2 anchor_pos, float width_px, float rot_deg, Color tint, bool flipped_y) {
    if (g_spoiler_atlas.id == 0) return false;
    const SpoilerItem* item = FindSheetItem(g_spoiler_sheet, group, style);
    if (item == nullptr) return false;
    const float cw = static_cast<float>(g_spoiler_sheet.cell_w);
    const float ch = static_cast<float>(g_spoiler_sheet.cell_h);
    const Rectangle src{
        static_cast<float>(item->cell % g_spoiler_sheet.columns) * cw + 0.5f,
        static_cast<float>(item->cell / g_spoiler_sheet.columns) * ch + 0.5f,
        cw - 1.0f,
        flipped_y ? -(ch - 1.0f) : (ch - 1.0f)
    };
    const float dh = width_px * (ch / cw);
    const Vector2 origin{width_px * item->ax, flipped_y ? dh * (1.0f - item->ay) : dh * item->ay};
    DrawTexturePro(g_spoiler_atlas, src, Rectangle{anchor_pos.x, anchor_pos.y, width_px, dh}, origin, flipped_y ? -rot_deg : rot_deg, tint);
    return true;
}

bool SpoilerIsFlush(const std::string& group, int style) {
    const SpoilerItem* item = FindSheetItem(g_spoiler_sheet, group, style);
    return item != nullptr && item->flush;
}

bool SpoilerIsPainted(const std::string& group, int style) {
    const SpoilerItem* item = FindSheetItem(g_spoiler_sheet, group, style);
    return item != nullptr && item->painted;
}

bool DrawSpoilerThumb(const std::string& group, int style, Rectangle box, Color tint) {
    if (g_spoiler_atlas.id == 0) return false;
    const SpoilerItem* item = FindSheetItem(g_spoiler_sheet, group, style);
    if (item == nullptr) return false;
    const float cw = static_cast<float>(g_spoiler_sheet.cell_w);
    const float ch = static_cast<float>(g_spoiler_sheet.cell_h);
    const bool whole = item->box[2] <= 0.0f;
    const Rectangle src{
        static_cast<float>(item->cell % g_spoiler_sheet.columns) * cw + (whole ? 0.5f : item->box[0]),
        static_cast<float>(item->cell / g_spoiler_sheet.columns) * ch + (whole ? 0.5f : item->box[1]),
        whole ? cw - 1.0f : item->box[2],
        whole ? ch - 1.0f : item->box[3]
    };
    // The small ones are not blown up to the size of the large ones
    const float scale = std::min({box.width / src.width, box.height / src.height, box.width / (cw * 0.52f)});
    const float dw = src.width * scale;
    const float dh = src.height * scale;
    DrawTexturePro(g_spoiler_atlas, src, Rectangle{box.x + (box.width - dw) * 0.5f, box.y + (box.height - dh) * 0.5f, dw, dh}, Vector2{0.0f, 0.0f}, 0.0f, tint);
    return true;
}

void SetAeroAtlas(Texture2D atlas, const SpoilerSheet& sheet) {
    g_aero_atlas = atlas;
    g_aero_sheet = sheet;
    GenTextureMipmaps(&g_aero_atlas);
    SetTextureFilter(g_aero_atlas, TEXTURE_FILTER_TRILINEAR);
    SetTextureWrap(g_aero_atlas, TEXTURE_WRAP_CLAMP);
}

void UnloadAeroArt() {
    if (g_aero_atlas.id == 0) return;
    UnloadTexture(g_aero_atlas);
    g_aero_atlas = Texture2D{};
}

bool HasAeroArt(const std::string& group) {
    if (g_aero_atlas.id == 0) return false;
    const auto it = g_aero_sheet.groups.find(group);
    return it != g_aero_sheet.groups.end() && !it->second.empty();
}

bool DrawAeroArt(const std::string& group, int style, Vector2 anchor_pos, float width_px, float rot_deg, Color tint, bool flipped_y) {
    if (g_aero_atlas.id == 0) return false;
    const SpoilerItem* item = FindSheetItem(g_aero_sheet, group, style);
    if (item == nullptr) return false;
    const float cw = static_cast<float>(g_aero_sheet.cell_w);
    const float ch = static_cast<float>(g_aero_sheet.cell_h);
    const Rectangle src{
        static_cast<float>(item->cell % g_aero_sheet.columns) * cw + 0.5f,
        static_cast<float>(item->cell / g_aero_sheet.columns) * ch + 0.5f,
        cw - 1.0f,
        flipped_y ? -(ch - 1.0f) : (ch - 1.0f)
    };
    const float dh = width_px * (ch / cw);
    const Vector2 origin{width_px * item->ax, flipped_y ? dh * (1.0f - item->ay) : dh * item->ay};
    DrawTexturePro(g_aero_atlas, src, Rectangle{anchor_pos.x, anchor_pos.y, width_px, dh}, origin, flipped_y ? -rot_deg : rot_deg, tint);
    return true;
}

bool DrawAeroThumb(const std::string& group, int style, Rectangle box, Color tint) {
    if (g_aero_atlas.id == 0) return false;
    const SpoilerItem* item = FindSheetItem(g_aero_sheet, group, style);
    if (item == nullptr) return false;
    const float cw = static_cast<float>(g_aero_sheet.cell_w);
    const float ch = static_cast<float>(g_aero_sheet.cell_h);
    const Rectangle src{
        static_cast<float>(item->cell % g_aero_sheet.columns) * cw + 0.5f,
        static_cast<float>(item->cell / g_aero_sheet.columns) * ch + 0.5f,
        cw - 1.0f,
        ch - 1.0f
    };
    const float scale = std::min(box.width / cw, box.height / ch);
    const float dw = cw * scale;
    const float dh = ch * scale;
    DrawTexturePro(g_aero_atlas, src, Rectangle{box.x + (box.width - dw) * 0.5f, box.y + (box.height - dh) * 0.5f, dw, dh}, Vector2{0.0f, 0.0f}, 0.0f, tint);
    return true;
}

}  // namespace drag
