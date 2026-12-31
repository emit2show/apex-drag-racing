#include "ui_widgets.h"
#include "ui_style.h"
#include "ui_text.h"

#include <string>
#include <unordered_map>

namespace drag {

PadMenu g_pad_menu;
bool g_pointer_blocked = false;

bool DrawInteractiveButton(Rectangle rect, const char* label, bool selected, Color accent) {
    const bool focused = g_pad_menu.Active() && g_pad_menu.Add(rect);
    Vector2 mp = GetMousePosition();
    bool hovered = !g_pointer_blocked && CheckCollisionPointRec(mp, rect);
    bool active = selected || hovered || focused;

    // Concept B Kinetic Street button:
    // - Hero primary CTA (selected & wide): solid Acid Volt Lime skewed blade with pitch-black inverted text & Magenta offset shadow
    // - Active/Focused/Hovered: solid high-contrast fill (Acid Volt Lime or vibrant accent) with inverted pitch-black text
    // - Idle: pitch asphalt black with razor-sharp stark-white outline & crisp italic text
    const bool has_label = (label != nullptr && label[0] != '\0');
    const bool hero_cta = selected && has_label && rect.width >= 360.0f && rect.height >= 38.0f;
    const bool use_volt = hero_cta || (focused && !selected && has_label);
    const Color solid = use_volt ? look::kVolt : look::Readable(accent);
    const bool highlighted_selected = selected && (hovered || focused);
    const Color fill_color = highlighted_selected ? RAYWHITE : (selected ? solid : look::Mix(look::kSurface, solid, 0.85f));
    const float lum = (0.30f * fill_color.r + 0.59f * fill_color.g + 0.11f * fill_color.b) / 255.0f;
    const Color active_ink = lum >= 0.56f ? look::kInk : RAYWHITE;

    if (hero_cta) {
        const float slant = std::min(14.0f, rect.height * 0.30f);
        if (highlighted_selected) {
            look::SkewBlade(rect, slant, RAYWHITE, look::kCrimson, 2.4f, look::kVolt);
        } else {
            look::SkewBlade(rect, slant, look::kVolt, look::kInk, 1.4f, look::kCrimson);
        }
    } else if (!has_label && active) {
        // Custom-content list row (e.g. Dealership/Career row with its own white text on top): dark elevated slate + Acid Volt Lime frame
        DrawRectangleRec(rect, Color{24, 28, 36, 244});
        DrawRectangleRec(Rectangle{rect.x, rect.y, 4.0f, rect.height}, look::kVolt);
        DrawRectangleLinesEx(rect, 1.6f, look::kVolt);
    } else if (active) {
        DrawRectangleRec(Rectangle{rect.x + 3.0f, rect.y + 3.0f, rect.width, rect.height},
                         highlighted_selected ? look::kVolt : (selected ? look::Faint(look::kCrimson, 0.85f) : Color{0, 0, 0, 120}));
        DrawRectangleRec(rect, fill_color);
        DrawRectangleLinesEx(rect, highlighted_selected ? 2.4f : 1.8f,
                             highlighted_selected ? look::kCrimson : (focused ? RAYWHITE : look::Faint(RAYWHITE, 0.65f)));
    } else {
        DrawRectangleRec(rect, Color{11, 12, 16, 232});
        DrawRectangleLinesEx(rect, 1.35f, Color{255, 255, 255, 138});
        // Subtle category color edge bar on left
        if (rect.height >= 24.0f) {
            DrawRectangleRec(Rectangle{rect.x, rect.y, 3.0f, rect.height}, look::Faint(look::Readable(accent), 0.90f));
        }
    }

    const std::string text = label;
    if (!text.empty()) {
        const Color ink = active ? active_ink : RAYWHITE;
        const int base_sz = hero_cta ? 25 : (rect.height >= 38.0f ? 21 : 17);
        if (look::HasKeys(text)) {
            int font_sz = (rect.height >= 40.0f) ? 18 : 15;
            while (font_sz > 10 && look::TextWidth(text, font_sz) > rect.width - 16.0f) --font_sz;
            look::Text(text, rect.x + (rect.width - look::TextWidth(text, font_sz)) * 0.5f, rect.y + (rect.height - static_cast<float>(font_sz)) * 0.5f, font_sz, ink);
        } else {
            look::DisplayCentered(text, rect.x + rect.width * 0.5f, rect.y + (rect.height - static_cast<float>(base_sz)) * 0.5f, base_sz, rect.width - 20.0f, ink, !active);
        }
    }

    if (focused) DrawFocusRow(rect);
    return (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || (focused && g_pad_menu.Press());
}

bool DrawSignButton(Rectangle rect, look::Sign sign, const char* label, bool selected, Color accent) {
    const bool pressed = DrawInteractiveButton(rect, "", selected, accent);
    int size = rect.height >= 36.0f ? 18 : 15;
    while (size > 10 && look::TextWidth(label, size) > rect.width - 60.0f) --size;
    const float w = look::TextWidth(label, size);
    const float x = rect.x + (rect.width - w + 32.0f) * 0.5f;
    const Color solid = look::Readable(accent);
    const float lum = (0.30f * solid.r + 0.59f * solid.g + 0.11f * solid.b) / 255.0f;
    const Color ink = selected ? (lum >= 0.56f ? look::kInk : RAYWHITE) : RAYWHITE;
    look::DrawSign(sign, Vector2{x - 20.0f, rect.y + rect.height * 0.5f}, 22.0f, selected ? ink : look::Readable(accent));
    look::Text(label, x, rect.y + (rect.height - static_cast<float>(size)) * 0.5f, size, ink);
    return pressed;
}

uint8_t ToByte(float unit) { return static_cast<uint8_t>(std::lround(std::clamp(unit, 0.0f, 1.0f) * 255.0f)); }

void DrawFocusRow(Rectangle r) {
    const Rectangle ring{r.x - 2.0f, r.y - 2.0f, r.width + 4.0f, r.height + 4.0f};
    DrawRectangleLinesEx(ring, 2.2f, look::kCrimson);
    look::CornerBrackets(Rectangle{r.x - 5.0f, r.y - 5.0f, r.width + 10.0f, r.height + 10.0f}, RAYWHITE, 10.0f, 2.4f);
}

namespace {

float BlockStep(float height) { return std::clamp(height * 0.64f, 5.2f, 9.5f); }

}  // namespace

void DrawMeter(Rectangle r, float part, Color c, bool from_right, bool quiet, bool empty) {
    // Concept B skewed kinetic parallelogram micro-bars
    const float clamped = std::clamp(part, 0.0f, 1.0f);
    const int blocks = std::max(6, static_cast<int>(r.width / BlockStep(r.height)));
    const float step = r.width / static_cast<float>(blocks);
    const float wide = step * 0.72f;
    const float slant = std::min(4.0f, r.height * 0.30f);
    const float lit = clamped * static_cast<float>(blocks);
    const Color dark{34, 37, 46, static_cast<unsigned char>(c.a * 4 / 5)};
    const Color on = quiet ? look::Mix(c, Color{48, 52, 62, c.a}, 0.42f) : c;
    for (int i = 0; i < blocks; ++i) {
        const float x = from_right ? r.x + r.width - static_cast<float>(i) * step - wide : r.x + static_cast<float>(i) * step;
        const float k = std::clamp(lit - static_cast<float>(i), 0.0f, 1.0f);
        const Rectangle b{x, r.y, wide, r.height};
        if (k < 1.0f && empty) look::SkewBlade(b, slant, dark);
        if (k > 0.05f) look::SkewBlade(b, slant, look::Faint(on, k));
    }
}

void DrawMeterKnob(Rectangle r, float part, bool held) {
    const float x = r.x + r.width * std::clamp(part, 0.0f, 1.0f);
    const Rectangle k{x - 5.0f, r.y - 5.0f, 10.0f, r.height + 10.0f};
    look::SkewBlade(k, 3.0f, held ? look::kVolt : RAYWHITE, look::kInk, 1.5f);
}

void DrawSteps(Rectangle r, int done, int count, Color c) {
    if (count <= 0) return;
    const float step = (r.width + 3.0f) / static_cast<float>(count);
    for (int i = 0; i < count; ++i) {
        look::SkewBlade(Rectangle{r.x + step * static_cast<float>(i), r.y, step - 3.0f, r.height}, 2.5f, i < done ? c : Color{255, 255, 255, 42});
    }
}

bool DrawSliderRow(Rectangle rect,
                   const char* label,
                   const char* value_str,
                   float norm_val,
                   bool selected,
                   float& out_new_norm,
                   Color bar_col) {
    Vector2 mp = GetMousePosition();
    bool hovered = !g_pointer_blocked && CheckCollisionPointRec(mp, rect);
    look::Box(rect, (selected || hovered) ? Color{22, 24, 32, 246} : Color{11, 12, 16, 236}, selected ? look::kVolt : Color{62, 66, 78, 220}, selected ? 1.8f : 1.0f);
    if (selected) DrawRectangleRec(Rectangle{rect.x, rect.y, 4.0f, rect.height}, look::kVolt);
    const float text_y = rect.y + (rect.height - 15.0f) * 0.5f;
    const Rectangle bar{rect.x + rect.width * 0.44f, rect.y + (rect.height - 12.0f) * 0.5f, rect.width * 0.34f, 12.0f};
    DrawTextFit(label, rect.x + 12.0f, text_y, 15, bar.x - rect.x - 20.0f, selected ? RAYWHITE : Color{216, 220, 228, 255});
    DrawMeter(bar, norm_val, selected ? look::kVolt : bar_col);
    DrawMeterKnob(bar, norm_val, selected);
    look::DisplayText(value_str, bar.x + bar.width + 16.0f, text_y - 2.0f, 18, look::kVolt, false);

    if (!g_pointer_blocked && IsMouseButtonDown(MOUSE_BUTTON_LEFT) &&
        CheckCollisionPointRec(mp, Rectangle{bar.x - 10.0f, rect.y, bar.width + 20.0f, rect.height})) {
        out_new_norm = std::clamp((mp.x - bar.x) / bar.width, 0.0f, 1.0f);
        return true;
    }
    return false;
}

int IndexOf(const GameDatabase& db, const OwnedCar& car) {
    static std::unordered_map<std::string, int> known;
    std::string key;
    key.reserve(560);
    for (const std::string* part : {&car.car_id, &car.engine_id, &car.gearbox_id, &car.drive, &car.fi_id, &car.nos_id, &car.tuning.fuel_id}) {
        key += *part;
        key += '|';
    }
    for (const MechSlot& slot : kMechSlots) {
        key += car.*slot.car;
        key += '|';
    }
    for (int style : {car.nos_bottles, car.bodykit_preset, car.front_bumper_style, car.rear_bumper_style, car.side_skirt_style, car.hood_style, car.spoiler_style, car.interior_style,
                      car.rim_size_inch, static_cast<int>(std::lround(car.tire_profile * 1000.0f)), static_cast<int>(std::lround(car.tuning.boost_target_bar * 1000.0f)),
                      static_cast<int>(std::lround(car.tuning.ignition_deg * 1000.0f)), static_cast<int>(std::lround(car.tuning.lambda * 1000.0f))}) {
        key += std::to_string(style);
        key += ',';
    }
    const auto it = known.find(key);
    if (it != known.end()) return it->second;
    if (known.size() > 900) known.clear();
    return known.emplace(std::move(key), PerformanceIndex(db, car)).first->second;
}

float DrawClassBadge(int index, float x, float y, float height) {
    // Concept B exact skewed S1 824 plate: vivid class/magenta left block + pitch-black right block + Acid Volt Lime PI number
    const CarClass c = ClassOf(index);
    const RGBAColor k = ClassColor(c);
    const Color col{k.r, k.g, k.b, 255};
    // Longer names and four figures take part of each other's place, so the plate keeps its width wherever it goes
    const size_t letters = std::char_traits<char>::length(ClassName(c));
    const float w = height * 2.75f;
    const float letter = height * (letters > 2 ? 1.38f : 1.15f);
    const float slant = height * 0.28f;
    const int size = static_cast<int>(height * 0.74f);
    look::SkewBlade(Rectangle{x, y, w, height}, slant, look::kInk, col, 1.6f);
    look::SkewBlade(Rectangle{x, y, letter + slant * 0.6f, height}, slant, col);
    const float lum = (0.30f * col.r + 0.59f * col.g + 0.11f * col.b) / 255.0f;
    look::DisplayCentered(ClassName(c), x + letter * 0.52f + slant * 0.25f, y + height * 0.14f, size, letter - 2.0f, lum > 0.62f ? look::kInk : RAYWHITE, false);
    look::DisplayCentered(std::to_string(index), x + letter + (w - letter) * 0.46f, y + height * 0.14f, size, w - letter - 6.0f, look::kVolt, false);
    return w;
}

float DrawMasteryBadge(const OwnedCar& car, float x, float y, float height) {
    const int goals = car.MasteryGoals();
    if (goals <= 0) return 0.0f;
    static constexpr Color kTierCols[4] = {
        {214, 140, 82, 255},   // Bronze
        {210, 218, 230, 255},  // Prata
        {255, 206, 48, 255},   // Ouro
        {212, 255, 0, 255},    // Lenda (Acid Volt)
    };
    const Color c = kTierCols[std::clamp(goals - 1, 0, 3)];
    const std::string label = goals >= 4 ? std::string("LENDA +10%") : std::string(car.MasteryLabel()) + " " + std::to_string(goals) + "/4";
    const int sz = std::max(12, static_cast<int>(height * 0.66f));
    const float w = look::DisplayTextWidth(label, sz) + height * 1.15f;
    const Rectangle r{x, y, w, height};
    look::SkewBlade(r, height * 0.28f, goals >= 4 ? look::kVolt : look::kInk, c, 1.5f);
    look::DisplayCentered(label, x + w * 0.5f, y + (height - static_cast<float>(sz)) * 0.5f, sz, w - 12.0f, goals >= 4 ? look::kInk : c, false);
    return w;
}

bool ButtonHeld(Rectangle rect) {
    return !g_pointer_blocked && IsMouseButtonDown(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), rect);
}

}  // namespace drag
