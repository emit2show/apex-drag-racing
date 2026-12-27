#include "ui_widgets.h"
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

    Color bg = active ? accent : Color{24, 29, 40, 238};
    if (hovered && !selected) {
        bg = Color{static_cast<unsigned char>(accent.r * 0.65f),
                   static_cast<unsigned char>(accent.g * 0.65f),
                   static_cast<unsigned char>(accent.b * 0.65f), 240};
    }
    // Flat, lit from above, with the colour of the action at the foot
    const Color top{static_cast<unsigned char>(std::min(255, bg.r * 118 / 100)), static_cast<unsigned char>(std::min(255, bg.g * 118 / 100)), static_cast<unsigned char>(std::min(255, bg.b * 118 / 100)), bg.a};
    const Color low{static_cast<unsigned char>(bg.r * 78 / 100), static_cast<unsigned char>(bg.g * 78 / 100), static_cast<unsigned char>(bg.b * 78 / 100), bg.a};
    DrawRectangleGradientV(static_cast<int>(rect.x), static_cast<int>(rect.y), static_cast<int>(rect.width), static_cast<int>(rect.height), top, low);
    if (!active) DrawRectangleRec(Rectangle{rect.x, rect.y + rect.height - 2.0f, rect.width, 2.0f}, Color{accent.r, accent.g, accent.b, 150});
    DrawRectangleLinesEx(rect, active ? 2.0f : 1.0f, active ? Color{250, 250, 252, 235} : Color{78, 90, 116, 190});

    // Labels always stay inside their button, whatever the language or the car name
    int font_sz = (rect.height >= 40.0f) ? 19 : 16;
    while (font_sz > 10 && MeasureText(label, font_sz) > rect.width - 14.0f) --font_sz;
    int tw = MeasureText(label, font_sz);
    DrawText(label,
             static_cast<int>(rect.x + (rect.width - tw) * 0.5f),
             static_cast<int>(rect.y + (rect.height - font_sz) * 0.5f),
             font_sz, RAYWHITE);

    if (focused) {
        const Rectangle ring{rect.x - 4.0f, rect.y - 4.0f, rect.width + 8.0f, rect.height + 8.0f};
        DrawRectangleLinesEx(ring, 3.0f, Color{255, 190, 40, 255});
    }
    return (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || (focused && g_pad_menu.Press());
}

uint8_t ToByte(float unit) { return static_cast<uint8_t>(std::lround(std::clamp(unit, 0.0f, 1.0f) * 255.0f)); }

void DrawFocusRow(Rectangle r) {
    DrawRectangleLinesEx(Rectangle{r.x - 4.0f, r.y - 4.0f, r.width + 8.0f, r.height + 8.0f}, 3.0f, Color{255, 190, 40, 255});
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
    DrawRectangleRec(rect, (selected || hovered) ? Color{34, 42, 58, 242} : Color{20, 24, 34, 225});
    if (selected) {
        DrawRectangleLinesEx(rect, 2.0f, bar_col);
    }

    DrawText(label, static_cast<int>(rect.x + 12), static_cast<int>(rect.y + 9), 15, Color{225, 232, 245, 255});

    Rectangle bar{rect.x + rect.width * 0.44f, rect.y + 11.0f, rect.width * 0.34f, 12.0f};
    DrawRectangleRec(bar, Color{12, 15, 22, 255});
    float clamped = std::clamp(norm_val, 0.0f, 1.0f);
    if (clamped > 0.005f) {
        DrawRectangleRec(Rectangle{bar.x, bar.y, bar.width * clamped, bar.height}, bar_col);
    }
    DrawCircleV(Vector2{bar.x + bar.width * clamped, bar.y + 6.0f}, 7.0f, RAYWHITE);

    DrawText(value_str, static_cast<int>(bar.x + bar.width + 14.0f), static_cast<int>(rect.y + 9), 15, Color{250, 215, 65, 255});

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
    key.reserve(320);
    for (const std::string* part : {&car.car_id, &car.engine_id, &car.intake_id, &car.exhaust_id, &car.camshaft_id, &car.internals_id, &car.ecu_id, &car.weight_id, &car.brakes_id,
                                    &car.clutch_id, &car.tires_id, &car.gearbox_id, &car.drive, &car.diff_id, &car.suspension_id, &car.wheelie_id, &car.intercooler_id,
                                    &car.oil_cooler_id, &car.fuel_cooler_id, &car.fi_id, &car.nos_id, &car.tuning.fuel_id}) {
        key += *part;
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
    DrawRectangleRec(Rectangle{x, y, w, height}, Color{240, 243, 248, 255});
    DrawRectangleRec(Rectangle{x, y, letter + height * 0.2f, height}, Color{k.r, k.g, k.b, 255});
    DrawRectangleRec(Rectangle{x + letter, y, height * 0.2f, height}, Color{240, 243, 248, 255});
    DrawTextCentered(ClassName(c), x + letter * 0.5f, y + height * 0.16f, size, letter - 4.0f, RAYWHITE);
    DrawTextCentered(std::to_string(index), x + letter + (w - letter) * 0.5f, y + height * 0.16f, size, w - letter - 6.0f, Color{18, 22, 32, 255});
    return w;
}

bool ButtonHeld(Rectangle rect) {
    return !g_pointer_blocked && IsMouseButtonDown(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), rect);
}

}  // namespace drag
