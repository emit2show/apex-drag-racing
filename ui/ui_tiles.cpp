#include "ui_tiles.h"
#include "../core/video.h"
#include "ui_style.h"
#include "ui_text.h"
#include "../render/icon_art.h"

#include <algorithm>
#include <cmath>

namespace drag {

namespace {

bool IsMechanicalPartIcon(TileIcon icon) {
    return icon == TileIcon::PISTON || icon == TileIcon::BRAKE || icon == TileIcon::AXLE ||
           icon == TileIcon::TYRE || icon == TileIcon::WING || icon == TileIcon::GEARS;
}

// High-contrast monochrome/inverted Concept B geometric vector glyphs
void DrawStreetGlyph(TileIcon icon, Vector2 c, float size, Color ink, Color accent) {
    const float u = size * 0.34f;
    const float sw = std::max(1.8f, size * 0.075f);
    auto at = [&](float x, float y) { return Vector2{c.x + x * u, c.y + y * u}; };
    auto line = [&](float x0, float y0, float x1, float y1, Color col) {
        DrawLineEx(at(x0, y0), at(x1, y1), sw, col);
        DrawCircleV(at(x0, y0), sw * 0.45f, col);
        DrawCircleV(at(x1, y1), sw * 0.45f, col);
    };

    switch (icon) {
        case TileIcon::WRENCH:
            line(-0.65f, 0.65f, 0.35f, -0.35f, ink);
            DrawRing(at(0.50f, -0.50f), u * 0.24f, u * 0.44f, 25.0f, 295.0f, 14, accent);
            break;
        case TileIcon::BRUSH:
            line(-0.68f, 0.58f, 0.44f, -0.54f, ink);
            DrawTriangle(at(0.45f, -0.78f), at(0.20f, -0.28f), at(0.70f, -0.28f), accent);
            line(-0.68f, 0.72f, 0.64f, 0.72f, accent);
            break;
        case TileIcon::CAR:
            line(-0.82f, 0.24f, 0.82f, 0.24f, ink);
            line(-0.74f, -0.06f, -0.30f, -0.44f, accent);
            line(-0.30f, -0.44f, 0.28f, -0.44f, accent);
            line(0.28f, -0.44f, 0.64f, -0.06f, accent);
            DrawRing(at(-0.46f, 0.30f), u * 0.12f, u * 0.25f, 0.0f, 360.0f, 14, ink);
            DrawRing(at(0.48f, 0.30f), u * 0.12f, u * 0.25f, 0.0f, 360.0f, 14, ink);
            break;
        case TileIcon::GAUGE:
            DrawRing(at(0.0f, 0.14f), u * 0.64f, u * 0.84f, 160.0f, 325.0f, 18, ink);
            DrawRing(at(0.0f, 0.14f), u * 0.64f, u * 0.84f, 325.0f, 380.0f, 8, look::kCrimson);
            line(0.0f, 0.14f, 0.48f, -0.34f, accent);
            break;
        case TileIcon::FOLDER:
            DrawRectangleLinesEx(Rectangle{c.x - u * 0.66f, c.y - u * 0.72f, u * 1.32f, u * 1.44f}, sw, ink);
            line(-0.38f, -0.30f, 0.38f, -0.30f, accent);
            line(-0.38f, 0.08f, 0.38f, 0.08f, ink);
            line(-0.38f, 0.42f, 0.18f, 0.42f, ink);
            break;
        case TileIcon::BULB:
            DrawRing(at(0.0f, -0.14f), u * 0.34f, u * 0.52f, 0.0f, 360.0f, 16, accent);
            line(-0.22f, 0.52f, 0.22f, 0.52f, ink);
            line(-0.16f, 0.74f, 0.16f, 0.74f, ink);
            break;
        case TileIcon::TAG:
            line(-0.68f, 0.05f, -0.05f, -0.66f, ink);
            line(-0.05f, -0.66f, 0.62f, -0.66f, ink);
            line(0.62f, -0.66f, 0.62f, 0.02f, ink);
            line(0.62f, 0.02f, -0.02f, 0.68f, ink);
            line(-0.02f, 0.68f, -0.68f, 0.05f, ink);
            DrawCircleV(at(0.30f, -0.32f), u * 0.15f, accent);
            break;
        case TileIcon::FLAG:
            look::DrawSign(look::Sign::FLAG, c, u * 1.75f, ink);
            break;
        case TileIcon::DICE:
            DrawRectangleLinesEx(Rectangle{c.x - u * 0.66f, c.y - u * 0.66f, u * 1.32f, u * 1.32f}, sw, ink);
            DrawCircleV(at(-0.30f, -0.30f), u * 0.14f, accent);
            DrawCircleV(at(0.0f, 0.0f), u * 0.15f, accent);
            DrawCircleV(at(0.30f, 0.30f), u * 0.14f, accent);
            break;
        case TileIcon::ROAD:
            line(-0.74f, 0.74f, -0.26f, -0.74f, ink);
            line(0.74f, 0.74f, 0.26f, -0.74f, ink);
            line(0.0f, -0.60f, 0.0f, -0.26f, accent);
            line(0.0f, 0.0f, 0.0f, 0.34f, accent);
            line(0.0f, 0.56f, 0.0f, 0.78f, accent);
            break;
        case TileIcon::CALENDAR:
            DrawRectangleLinesEx(Rectangle{c.x - u * 0.68f, c.y - u * 0.54f, u * 1.36f, u * 1.24f}, sw, ink);
            line(-0.68f, -0.14f, 0.68f, -0.14f, accent);
            DrawPoly(at(0.0f, 0.28f), 5, u * 0.28f, -90.0f, accent);
            break;
        case TileIcon::CLOCK:
            DrawRing(at(0.0f, 0.10f), u * 0.54f, u * 0.70f, 0.0f, 360.0f, 18, ink);
            line(0.0f, 0.10f, 0.0f, -0.30f, accent);
            line(0.0f, 0.10f, 0.34f, 0.26f, ink);
            break;
        case TileIcon::SLIDERS:
            line(-0.72f, -0.44f, 0.72f, -0.44f, ink);
            line(-0.72f, 0.0f, 0.72f, 0.0f, ink);
            line(-0.72f, 0.44f, 0.72f, 0.44f, ink);
            DrawCircleV(at(-0.22f, -0.44f), u * 0.20f, accent);
            DrawCircleV(at(0.34f, 0.0f), u * 0.20f, accent);
            DrawCircleV(at(-0.05f, 0.44f), u * 0.20f, accent);
            break;
        case TileIcon::MAGIC:
            line(0.14f, -0.80f, -0.38f, 0.04f, accent);
            line(-0.38f, 0.04f, 0.18f, 0.04f, accent);
            line(0.18f, 0.04f, -0.18f, 0.80f, ink);
            break;
        case TileIcon::DISK:
            DrawRing(at(0.0f, 0.42f), u * 0.34f, u * 0.50f, 220.0f, 320.0f, 12, accent);
            DrawRing(at(0.0f, 0.42f), u * 0.68f, u * 0.84f, 215.0f, 325.0f, 14, ink);
            DrawCircleV(at(0.0f, 0.42f), u * 0.16f, accent);
            break;
        case TileIcon::QUESTION:
            DrawRing(at(0.0f, -0.26f), u * 0.24f, u * 0.40f, 180.0f, 415.0f, 14, ink);
            line(0.18f, -0.02f, 0.0f, 0.20f, ink);
            DrawCircleV(at(0.0f, 0.56f), u * 0.15f, accent);
            break;
        case TileIcon::ARROW_DOWN:
            line(0.0f, -0.68f, 0.0f, 0.28f, accent);
            line(-0.38f, -0.08f, 0.0f, 0.32f, accent);
            line(0.38f, -0.08f, 0.0f, 0.32f, accent);
            line(-0.62f, 0.64f, 0.62f, 0.64f, ink);
            break;
        case TileIcon::POWER:
            DrawRing(at(0.0f, 0.08f), u * 0.48f, u * 0.64f, -55.0f, 235.0f, 18, ink);
            line(0.0f, -0.74f, 0.0f, -0.02f, accent);
            break;
        case TileIcon::TROPHY:
            line(-0.46f, -0.64f, 0.46f, -0.64f, accent);
            line(-0.46f, -0.64f, -0.32f, 0.06f, accent);
            line(0.46f, -0.64f, 0.32f, 0.06f, accent);
            line(-0.32f, 0.06f, 0.32f, 0.06f, accent);
            line(0.0f, 0.08f, 0.0f, 0.54f, ink);
            line(-0.42f, 0.64f, 0.42f, 0.64f, ink);
            break;
        case TileIcon::CAMERA:
            DrawRectangleLinesEx(Rectangle{c.x - u * 0.72f, c.y - u * 0.46f, u * 1.44f, u * 1.04f}, sw, ink);
            DrawRing(at(0.0f, 0.06f), u * 0.20f, u * 0.36f, 0.0f, 360.0f, 16, accent);
            break;
        case TileIcon::MOON:
            look::DrawSign(look::Sign::NIGHT, c, u * 1.55f, accent);
            break;
        case TileIcon::HORN:
            look::Chevrons(c.x - u * 0.76f, c.y - u * 0.52f, u * 1.04f, 3, accent, true);
            break;
        case TileIcon::COG:
            DrawRing(c, u * 0.26f, u * 0.50f, 0.0f, 360.0f, 18, ink);
            for (int i = 0; i < 8; ++i) {
                const float a = static_cast<float>(i) * PI * 0.25f;
                line(std::cos(a) * 0.52f, std::sin(a) * 0.52f, std::cos(a) * 0.78f, std::sin(a) * 0.78f, accent);
            }
            break;
        case TileIcon::KEY:
            look::DrawSign(look::Sign::KEY, c, u * 1.60f, accent);
            break;
        default:
            break;
    }
}

}  // namespace

void DrawTileIcon(TileIcon icon, Vector2 centre, float size) {
    if (icon == TileIcon::NONE) return;
    if (IsMechanicalPartIcon(icon)) {
        static constexpr const char* kPictures[] = {"",         "ui_wrench",    "ui_brush", "ui_car",       "ui_gauge",  "ui_folder", "ui_bulb",  "ui_tag",  "ui_flag",  "ui_dice", "ui_road",     "ui_calendar",
                                                    "ui_clock", "internals_s2", "brakes_s2", "gearbox_s6_seq", "tires_s3", "ui_wing",   "eng_v8",   "ui_sliders", "ui_magic", "ui_disk", "ui_question", "ui_down", "ui_power",
                                                    "ui_trophy", "ui_camera", "ui_moon", "ui_horn", "ui_cog", "ui_key"};
        DrawIconArt(kPictures[static_cast<size_t>(icon)], Rectangle{centre.x - size * 0.5f, centre.y - size * 0.5f, size, size});
        return;
    }
    DrawStreetGlyph(icon, centre, size, RAYWHITE, look::kVolt);
}

void DrawSlanted(Rectangle r, float slant, Color c) {
    const Vector2 tl{r.x + slant, r.y};
    const Vector2 tr{r.x + r.width + slant, r.y};
    const Vector2 bl{r.x, r.y + r.height};
    const Vector2 br{r.x + r.width, r.y + r.height};
    DrawTriangle(tl, bl, br, c);
    DrawTriangle(tl, br, tr, c);
}

float DrawRibbon(const std::string& text, float x, float y, float height, Color color) {
    const int size = static_cast<int>(height * 0.68f);
    const float w = look::DisplayTextWidth(text, size) + height * 1.35f;
    const float slant = height * 0.32f;
    look::SkewBlade(Rectangle{x, y, w, height}, slant, look::kInk, color, 1.6f);
    look::DisplayText(text, x + height * 0.55f, y + height * 0.16f, size, RAYWHITE, false);
    look::SlashTicks(x + w + 6.0f, y + height * 0.25f, height * 0.50f, 3, look::Faint(color, 0.85f));
    return w + height * 1.15f;
}

float DrawPageTitle(const std::string& text) {
    constexpr float kTall = 56.0f;
    const float from = Video::Left();
    const float vw = Video::Width();

    // Pitch-asphalt translucent top bar with stark 1px bottom hairline
    DrawRectangleGradientV(static_cast<int>(from), 0, static_cast<int>(vw), static_cast<int>(kTall), Color{9, 10, 13, 244}, Color{9, 10, 13, 224});
    DrawRectangleRec(Video::Across(kTall - 1.0f, 1.0f), Color{255, 255, 255, 48});

    // Concept B Acid Volt Lime slanted title blade with pitch-black inverted bold italic text
    const float title_w = look::DisplayTextWidth(text, 28);
    const float blade_w = std::max(230.0f, title_w + 56.0f);
    const Rectangle blade{18.0f, 9.0f, blade_w, 38.0f};
    look::SkewBlade(blade, 12.0f, look::kVolt, BLANK, 0.0f, look::kCrimson);
    look::DisplayText(text, blade.x + 24.0f, blade.y + 5.0f, 28, look::kInk, false);
    look::SlashTicks(blade.x + blade.width + 8.0f, blade.y + 12.0f, 16.0f, 3, Color{255, 255, 255, 110});
    return blade.x + blade.width + 32.0f;
}

void DrawPanel(Rectangle r) {
    look::Box(r, Color{10, 11, 15, 232}, Color{84, 88, 100, 210}, 1.2f);
}

void DrawTileBack(const Tile& t, bool focused) {
    const Rectangle r = t.rect;
    if (t.stage) {
        // Concept B Hero CTA blade: Acid Volt Lime idle, flips to Stark White + Crimson outline when focused so selection is unmistakable!
        const float slant = std::min(16.0f, r.height * 0.30f);
        if (focused) {
            look::SkewBlade(r, slant, RAYWHITE, look::kCrimson, 2.6f, look::kVolt);
        } else {
            look::SkewBlade(r, slant, look::kVolt, look::kInk, 1.4f, look::kCrimson);
        }
        return;
    }

    // Concept B Kinetic Street Diagonal Blade:
    // Focused = SOLID ACID VOLT LIME with PITCH-BLACK INVERTED TEXT + Magenta shadow
    // Unfocused = Pitch-Black Asphalt with crisp STARK-WHITE outline
    const float slant = std::min(13.0f, r.height * 0.28f);
    if (focused) {
        look::SkewBlade(r, slant, look::kVolt, RAYWHITE, 2.0f, look::kCrimson);
    } else {
        const Color rim = (t.color.r == tile::kCoal.r && t.color.g == tile::kCoal.g && t.color.b == tile::kCoal.b)
            ? Color{255, 255, 255, 165}
            : look::Mix(RAYWHITE, look::Readable(t.color), 0.38f);
        look::SkewBlade(r, slant, Color{10, 11, 15, 224}, rim, 1.55f, Color{0, 0, 0, 120});
        // Subtle category color diagonal edge stripe on the left side of the blade
        if (t.color.r != tile::kCoal.r || t.color.g != tile::kCoal.g || t.color.b != tile::kCoal.b) {
            look::SkewBlade(Rectangle{r.x + 1.0f, r.y + 1.0f, slant + 5.0f, r.height - 2.0f}, slant * 0.96f,
                            look::Faint(look::Readable(t.color), 0.85f));
        }
    }
}

void DrawTileFront(const Tile& t, bool focused, float /*time*/) {
    const Rectangle r = t.rect;
    const bool invert = focused || t.stage;
    const Color ink = invert ? look::kInk : RAYWHITE;
    const Color sub_ink = invert ? Color{24, 28, 34, 220} : Color{168, 174, 186, 240};
    const float slant = std::min(15.0f, r.height * 0.30f);

    std::string main_title = t.title;
    std::replace(main_title.begin(), main_title.end(), '\n', ' ');

    if (t.stage) {
        // Bold hero Acid Volt CTA blade (e.g., "CORRER AGORA »" / "LOJA MECÂNICA »")
        const std::string cta = main_title + "  »";
        look::DisplayCentered(cta, r.x + r.width * 0.5f, r.y + (r.height - 28.0f) * 0.5f, 28, r.width - slant * 2.0f - 16.0f, look::kInk, false);
        return;
    }

    const bool compact = r.height < 46.0f;
    const bool has_hint = !t.hint.empty() && r.height >= 54.0f;
    const float pad_l = slant + 12.0f;
    const float pad_r = slant + 10.0f;

    if (compact) {
        // Ultra-sleek secondary kinetic blade: crisp centered Display Italic label
        float tx = r.x + pad_l;
        float tw = r.width - pad_l - pad_r;
        if (t.icon != TileIcon::NONE && r.width >= 150.0f) {
            const float isz = 22.0f;
            if (IsMechanicalPartIcon(t.icon)) DrawTileIcon(t.icon, Vector2{tx + isz * 0.5f, r.y + r.height * 0.5f}, isz);
            else DrawStreetGlyph(t.icon, Vector2{tx + isz * 0.5f, r.y + r.height * 0.5f}, isz, ink, invert ? look::kInk : look::kVolt);
            tx += isz + 8.0f;
            tw -= isz + 8.0f;
            look::DisplayFit(main_title, tx, r.y + (r.height - 18.0f) * 0.5f, 18, tw, ink, 12, !invert);
        } else {
            look::DisplayCentered(main_title, r.x + r.width * 0.5f, r.y + (r.height - 18.0f) * 0.5f, 18, r.width - pad_l - pad_r, ink, !invert);
        }
        return;
    }

    // Main bottom kinetic blade (height ~56-68px): razor-sharp Display Italic title + optional sub-hint
    const int title_sz = r.width >= 210.0f ? 24 : 20;
    if (has_hint) {
        look::DisplayCentered(main_title, r.x + r.width * 0.5f, r.y + r.height * 0.5f - 19.0f, title_sz, r.width - pad_l - pad_r, ink, !invert);
        DrawTextCentered(t.hint, r.x + r.width * 0.5f, r.y + r.height * 0.5f + 7.0f, 12, r.width - pad_l - pad_r, sub_ink);
    } else {
        look::DisplayCentered(main_title, r.x + r.width * 0.5f, r.y + (r.height - static_cast<float>(title_sz)) * 0.5f, title_sz, r.width - pad_l - pad_r, ink, !invert);
    }
}

void DrawOwnedTick(Vector2 c) {
    DrawRectangleRec(Rectangle{c.x - 10.0f, c.y - 10.0f, 20.0f, 20.0f}, look::kVolt);
    DrawLineEx(Vector2{c.x - 5.0f, c.y + 0.5f}, Vector2{c.x - 1.2f, c.y + 4.2f}, 2.6f, look::kInk);
    DrawLineEx(Vector2{c.x - 1.8f, c.y + 4.2f}, Vector2{c.x + 5.4f, c.y - 4.2f}, 2.6f, look::kInk);
}

}  // namespace drag
