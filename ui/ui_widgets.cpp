#include "ui_widgets.h"
#include "ui_text.h"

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
    DrawRectangleRounded(rect, 0.22f, 6, bg);
    DrawRectangleRoundedLinesEx(rect, 0.22f, 6, active ? 2.2f : 1.2f,
                                active ? RAYWHITE : Color{75, 86, 110, 200});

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
        DrawRectangleRoundedLinesEx(ring, 0.24f, 6, 3.0f, Color{255, 214, 64, 255});
    }
    return (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || (focused && g_pad_menu.Press());
}

uint8_t ToByte(float unit) { return static_cast<uint8_t>(std::lround(std::clamp(unit, 0.0f, 1.0f) * 255.0f)); }

void DrawFocusRow(Rectangle r) {
    DrawRectangleRoundedLinesEx(Rectangle{r.x - 5.0f, r.y - 5.0f, r.width + 10.0f, r.height + 10.0f}, 0.24f, 6, 3.0f, Color{255, 214, 64, 255});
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
    DrawRectangleRounded(rect, 0.18f, 4, (selected || hovered) ? Color{34, 42, 58, 242} : Color{20, 24, 34, 225});
    if (selected) {
        DrawRectangleRoundedLinesEx(rect, 0.18f, 4, 2.0f, bar_col);
    }

    DrawText(label, static_cast<int>(rect.x + 12), static_cast<int>(rect.y + 9), 15, Color{225, 232, 245, 255});

    Rectangle bar{rect.x + rect.width * 0.44f, rect.y + 11.0f, rect.width * 0.34f, 12.0f};
    DrawRectangleRounded(bar, 0.4f, 4, Color{12, 15, 22, 255});
    float clamped = std::clamp(norm_val, 0.0f, 1.0f);
    if (clamped > 0.005f) {
        DrawRectangleRounded(Rectangle{bar.x, bar.y, bar.width * clamped, bar.height}, 0.4f, 4, bar_col);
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

bool ButtonHeld(Rectangle rect) {
    return !g_pointer_blocked && IsMouseButtonDown(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), rect);
}

}  // namespace drag
