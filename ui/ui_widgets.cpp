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

    // Dark glass; what is chosen or about to be pressed is lit with its own colour
    const Color lit = look::Readable(accent);
    const Color fill = look::Mix(Color{14, 19, 30, 232}, Color{accent.r, accent.g, accent.b, 245}, selected ? 0.44f : active ? 0.30f : 0.06f);
    if (selected) look::Glow(rect, accent, 0.68f);
    look::Box(rect, fill, active ? look::Faint(lit, 0.95f) : look::Mix(look::kEdge, accent, 0.32f), active ? 1.8f : 1.25f);
    look::Shine(rect, accent, active ? 0.42f : 0.12f);
    if (selected && rect.height >= 28.0f) {
        DrawRectangleRec(Rectangle{rect.x + 2.0f, rect.y + 6.0f, 3.0f, rect.height - 12.0f}, lit);
    }
    // The big one that leads somewhere has arrows running along it
    if (selected && rect.width >= 560.0f && rect.height >= 40.0f) {
        look::Chevrons(rect.x + 12.0f, rect.y + 4.0f, rect.height - 8.0f, 5, look::Faint(lit, 0.75f));
        look::Chevrons(rect.x + rect.width - 118.0f, rect.y + 4.0f, rect.height - 8.0f, 5, look::Faint(lit, 0.75f));
    }

    // Labels always stay inside their button, whatever the language or the car name
    const std::string text = label;
    if (!text.empty()) {
        int font_sz = (rect.height >= 40.0f) ? 19 : 16;
        while (font_sz > 10 && look::TextWidth(text, font_sz) > rect.width - 16.0f) --font_sz;
        look::Text(text, rect.x + (rect.width - look::TextWidth(text, font_sz)) * 0.5f, rect.y + (rect.height - static_cast<float>(font_sz)) * 0.5f, font_sz, active ? RAYWHITE : Color{224, 232, 246, 255});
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
    look::DrawSign(sign, Vector2{x - 20.0f, rect.y + rect.height * 0.5f}, 23.0f, look::Readable(accent));
    look::Text(label, x, rect.y + (rect.height - static_cast<float>(size)) * 0.5f, size, selected ? RAYWHITE : Color{214, 224, 242, 255});
    return pressed;
}

uint8_t ToByte(float unit) { return static_cast<uint8_t>(std::lround(std::clamp(unit, 0.0f, 1.0f) * 255.0f)); }

void DrawFocusRow(Rectangle r) {
    const Rectangle ring{r.x - 3.5f, r.y - 3.5f, r.width + 7.0f, r.height + 7.0f};
    look::Glow(ring, look::kGold, 0.62f, 9.0f);
    look::Box(ring, BLANK, look::Faint(look::kGold, 0.78f), 1.8f, 9.0f);
    look::CornerBrackets(Rectangle{r.x - 4.5f, r.y - 4.5f, r.width + 9.0f, r.height + 9.0f}, look::kGold, 12.0f, 2.5f);
}

namespace {

// How wide each block of a bar is, with the space after it
float BlockStep(float height) { return std::clamp(height * 0.60f, 4.6f, 9.0f); }

}  // namespace

void DrawMeter(Rectangle r, float part, Color c, bool from_right, bool quiet, bool empty) {
    const int blocks = std::max(6, static_cast<int>(r.width / BlockStep(r.height)));
    const float step = r.width / static_cast<float>(blocks);
    const float wide = step * 0.70f;
    const float lit = std::clamp(part, 0.0f, 1.0f) * static_cast<float>(blocks);
    const Color dark{50, 58, 76, static_cast<unsigned char>(c.a * 3 / 4)};
    const Color on = quiet ? look::Mix(c, Color{40, 46, 60, c.a}, 0.30f) : c;
    const Color top = look::Mix(on, Color{255, 255, 255, c.a}, 0.20f), low = look::Mix(on, Color{0, 0, 0, c.a}, 0.24f);
    for (int i = 0; i < blocks; ++i) {
        const float x = from_right ? r.x + r.width - static_cast<float>(i) * step - wide : r.x + static_cast<float>(i) * step;
        const float k = std::clamp(lit - static_cast<float>(i), 0.0f, 1.0f);     // the last one may be half lit
        const Rectangle b{x, r.y, wide, r.height};
        if (k < 1.0f && empty) DrawRectangleRec(b, dark);
        if (k > 0.05f) DrawRectangleGradientEx(b, look::Faint(top, k), look::Faint(low, k), look::Faint(low, k), look::Faint(top, k));
    }
    if (quiet || lit < 0.5f) return;
    const float w = r.width * std::clamp(part, 0.0f, 1.0f);
    const Rectangle halo{from_right ? r.x + r.width - w - 2.0f : r.x - 2.0f, r.y - 2.0f, w + 4.0f, r.height + 4.0f};
    DrawRectangleRec(halo, look::Faint(c, 0.09f));
}

void DrawMeterKnob(Rectangle r, float part, bool held) {
    const float x = r.x + r.width * std::clamp(part, 0.0f, 1.0f);
    const Rectangle k{x - 5.5f, r.y - 6.0f, 11.0f, r.height + 12.0f};
    if (held) look::Glow(k, look::kGold, 1.0f, 4.0f);
    look::Box(k, held ? look::kGold : Color{236, 241, 250, 255}, Color{10, 13, 20, 255}, 1.6f, 4.0f);
}

void DrawSteps(Rectangle r, int done, int count, Color c) {
    if (count <= 0) return;
    const float step = (r.width + 3.0f) / static_cast<float>(count);
    for (int i = 0; i < count; ++i) DrawRectangleRounded(Rectangle{r.x + step * static_cast<float>(i), r.y, step - 3.0f, r.height}, 0.8f, 3, i < done ? c : Color{255, 255, 255, 44});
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
    look::Box(rect, (selected || hovered) ? Color{32, 41, 58, 244} : Color{19, 24, 35, 232}, selected ? look::Readable(bar_col) : Color{46, 57, 80, 255}, selected ? 1.9f : 1.0f);
    if (selected) look::Shine(rect, bar_col, 0.20f);
    const float text_y = rect.y + (rect.height - 15.0f) * 0.5f;
    const Rectangle bar{rect.x + rect.width * 0.44f, rect.y + (rect.height - 13.0f) * 0.5f, rect.width * 0.34f, 13.0f};
    DrawTextFit(label, rect.x + 12.0f, text_y, 15, bar.x - rect.x - 20.0f, Color{225, 232, 245, 255});
    DrawMeter(bar, norm_val, bar_col);
    DrawMeterKnob(bar, norm_val, selected);
    DrawText(value_str, static_cast<int>(bar.x + bar.width + 16.0f), static_cast<int>(text_y), 15, Color{250, 215, 65, 255});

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
                      static_cast<int>(std::lround(car.tuning.ignition_deg * 100.0f)), static_cast<int>(std::lround(car.tuning.lambda * 1000.0f))}) {
        key += std::to_string(style);
        key += ',';
    }
    const auto it = known.find(key);
    if (it != known.end()) return it->second;
    if (known.size() > 900) known.clear();
    return known.emplace(std::move(key), PerformanceIndex(db, car)).first->second;
}

float DrawClassBadge(int index, float x, float y, float height) {
    const CarClass c = ClassOf(index);
    const RGBAColor k = ClassColor(c);
    const float w = height * 2.55f;
    const float letter = height * 1.15f;
    const int size = static_cast<int>(height * 0.70f);
    const float round = height * 0.16f;
    look::Box(Rectangle{x, y, w, height}, Color{242, 245, 250, 255}, BLANK, 0.0f, round);
    look::Box(Rectangle{x, y, letter + height * 0.10f, height}, Color{k.r, k.g, k.b, 255}, BLANK, 0.0f, round);
    DrawRectangleRec(Rectangle{x + letter - round, y, round + height * 0.10f, height}, Color{k.r, k.g, k.b, 255});
    look::Box(Rectangle{x, y, w, height}, BLANK, look::Mix(Color{k.r, k.g, k.b, 255}, RAYWHITE, 0.25f), 1.2f, round);
    DrawTextCentered(ClassName(c), x + letter * 0.5f, y + height * 0.16f, size, letter - 4.0f, RAYWHITE);
    DrawTextCentered(std::to_string(index), x + letter + (w - letter) * 0.5f, y + height * 0.16f, size, w - letter - 6.0f, Color{18, 22, 32, 255});
    return w;
}

float DrawMasteryBadge(const OwnedCar& car, float x, float y, float height) {
    const int goals = car.MasteryGoals();
    if (goals <= 0) return 0.0f;
    static constexpr Color kTierCols[4] = {
        {205, 132, 74, 255},   // Bronze
        {194, 208, 226, 255},  // Prata
        {255, 198, 64, 255},   // Ouro
        {255, 220, 92, 255},   // Lenda
    };
    const Color c = kTierCols[std::clamp(goals - 1, 0, 3)];
    const std::string label = goals >= 4 ? std::string("* LENDA +10%") : std::string(car.MasteryLabel()) + " " + std::to_string(goals) + "/4";
    const int sz = std::max(11, static_cast<int>(height * 0.56f));
    const float w = static_cast<float>(MeasureText(label.c_str(), sz)) + height * 0.72f;
    const Rectangle r{x, y, w, height};
    if (goals >= 4) look::Glow(r, c, 0.55f, height * 0.25f);
    look::Box(r, Color{16, 20, 30, 236}, c, goals >= 4 ? 1.8f : 1.3f, height * 0.25f);
    look::Shine(r, c, goals >= 4 ? 0.34f : 0.18f);
    DrawTextCentered(label, x + w * 0.5f, y + (height - static_cast<float>(sz)) * 0.5f, sz, w - 8.0f, c);
    return w;
}

bool ButtonHeld(Rectangle rect) {
    return !g_pointer_blocked && IsMouseButtonDown(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), rect);
}

}  // namespace drag
