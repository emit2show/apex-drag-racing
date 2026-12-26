#include "color_picker.h"
#include "ui_text.h"
#include "ui_widgets.h"

namespace drag {

namespace {

constexpr int kCols = 8;

bool SameRgb(RGBAColor a, RGBAColor b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

}  // namespace

std::string ColorName(const GameDatabase& db, RGBAColor c) {
    for (const auto& n : db.Palette()) {
        if (SameRgb(n.color, c)) return n.name;
    }
    return TextFormat("RGB %d, %d, %d", c.r, c.g, c.b);
}

bool DrawColorRow(Rectangle row, const char* label, const std::string& value, RGBAColor color, bool selected) {
    const bool hover = !g_pointer_blocked && CheckCollisionPointRec(GetMousePosition(), row);
    DrawRectangleRounded(row, 0.18f, 4, (selected || hover) ? Color{34, 42, 58, 242} : Color{20, 24, 34, 225});
    if (selected) DrawFocusRow(row);
    DrawText(label, static_cast<int>(row.x + 14.0f), static_cast<int>(row.y + row.height * 0.5f - 8.0f), 16, RAYWHITE);
    DrawTextFit(value, row.x + row.width * 0.42f, row.y + row.height * 0.5f - 8.0f, 16, row.width * 0.40f, Color{250, 214, 82, 255});
    const Rectangle chip{row.x + row.width - 84.0f, row.y + 6.0f, 72.0f, row.height - 12.0f};
    DrawRectangleRounded(chip, 0.3f, 5, Color{color.r, color.g, color.b, 255});
    DrawRectangleRoundedLinesEx(chip, 0.3f, 5, 1.5f, Color{210, 218, 232, 255});
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

void ColorPicker::SyncHsv(RGBAColor c) {
    if (SameRgb(c, hsv_rgb_)) return;
    hsv_ = ColorToHSV(Color{c.r, c.g, c.b, 255});
    hsv_rgb_ = c;
}

void ColorPicker::Open(const std::string& title, RGBAColor current, bool with_opacity) {
    open_ = true;
    fresh_ = true;
    title_ = title;
    before_ = current;
    with_opacity_ = with_opacity;
    page_ = Page::PALETTE;
    row_ = 0;
    cursor_ = -1;
    hsv_rgb_ = RGBAColor{static_cast<uint8_t>(current.r + 1), current.g, current.b, 0};
    SyncHsv(current);
}

void ColorPicker::Draw(const GameDatabase& db, const InputState& in, EngineAudioSynth& audio, Rectangle panel, RGBAColor& color) {
    if (!open_) return;
    const auto& colors = db.Palette();
    const int n = static_cast<int>(colors.size());
    if (cursor_ < 0) {
        // Start on the ready-made colour nearest to the current one
        int best = 1 << 30;
        for (int i = 0; i < n; ++i) {
            const RGBAColor c = colors[static_cast<size_t>(i)].color;
            const int d = std::abs(c.r - color.r) + std::abs(c.g - color.g) + std::abs(c.b - color.b);
            if (d < best) {
                best = d;
                cursor_ = i;
            }
        }
    }

    DrawRectangleRounded(panel, 0.05f, 6, Color{14, 18, 26, 250});
    DrawRectangleRoundedLinesEx(panel, 0.05f, 6, 1.8f, Color{80, 155, 245, 235});
    DrawTextFit(title_, panel.x + 18.0f, panel.y + 14.0f, 20, panel.width - 130.0f, Color{250, 210, 60, 255});
    const Rectangle now{panel.x + panel.width - 98.0f, panel.y + 10.0f, 80.0f, 28.0f};
    DrawRectangleRounded(now, 0.3f, 5, Color{color.r, color.g, color.b, 255});
    DrawRectangleRoundedLinesEx(now, 0.3f, 5, 1.5f, RAYWHITE);

    // Pages
    static constexpr const char* kPages[3] = {"Cores prontas", "RGB", "Matiz e brilho"};
    const int before_page = static_cast<int>(page_);
    int page = before_page;
    if (in.tab_prev) page = (page + 2) % 3;
    if (in.tab_next) page = (page + 1) % 3;
    const float tw = (panel.width - 32.0f) / 3.0f;
    for (int i = 0; i < 3; ++i) {
        if (DrawInteractiveButton(Rectangle{panel.x + 16.0f + tw * i, panel.y + 50.0f, tw - 8.0f, 34.0f}, kPages[i], page == i)) page = i;
    }
    if (page != before_page) {
        page_ = static_cast<Page>(page);
        row_ = 0;
        SyncHsv(color);
        audio.TriggerUiClick();
    }

    const float x = panel.x + 16.0f;
    const float w = panel.width - 32.0f;
    float y = panel.y + 100.0f;
    const float step = in.nav_right ? 0.03f : (in.nav_left ? -0.03f : 0.0f);
    float out = 0.0f;
    auto slider = [&](int row, const char* label, const char* value, float& v, Color bar) {
        if (row_ == row && step != 0.0f) v = std::clamp(v + step, 0.0f, 1.0f);
        const bool dragged = DrawSliderRow(Rectangle{x, y, w, 42.0f}, label, value, v, row_ == row, out, bar);
        if (dragged) {
            v = out;
            row_ = row;
        }
        y += 50.0f;
        return dragged || (row_ == row && step != 0.0f);
    };

    if (page_ == Page::PALETTE) {
        const int rows = (n + kCols - 1) / kCols;
        const bool on_grid = row_ == 0;
        const int before = cursor_;
        if (on_grid) {
            if (in.nav_left && cursor_ % kCols > 0) --cursor_;
            if (in.nav_right && cursor_ % kCols < kCols - 1 && cursor_ + 1 < n) ++cursor_;
            if (in.nav_up && cursor_ >= kCols) cursor_ -= kCols;
            if (in.nav_down) {
                if (cursor_ + kCols < n) cursor_ += kCols;
                else if (with_opacity_) row_ = 1;
            }
        } else if (in.nav_up) {
            row_ = 0;
        }
        const float cell = w / kCols;
        const float ch = std::min(cell, (panel.height - 100.0f - 66.0f - 34.0f - (with_opacity_ ? 50.0f : 0.0f)) / static_cast<float>(rows));
        for (int i = 0; i < n; ++i) {
            const Rectangle r{x + static_cast<float>(i % kCols) * cell + 3.0f, y + static_cast<float>(i / kCols) * ch + 3.0f, cell - 6.0f, ch - 6.0f};
            const RGBAColor c = colors[static_cast<size_t>(i)].color;
            DrawRectangleRounded(r, 0.22f, 6, Color{c.r, c.g, c.b, 255});
            DrawRectangleRoundedLinesEx(r, 0.22f, 6, 1.2f, Color{90, 102, 126, 255});
            if (i == cursor_) DrawFocusRow(r);
            if (!g_pointer_blocked && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), r)) {
                cursor_ = i;
                row_ = 0;
                color = RGBAColor{c.r, c.g, c.b, color.a};
                audio.TriggerUiClick();
            }
        }
        if (cursor_ != before) {
            const RGBAColor c = colors[static_cast<size_t>(cursor_)].color;
            color = RGBAColor{c.r, c.g, c.b, color.a};
            audio.TriggerUiClick();
        }
        y += ch * static_cast<float>(rows) + 6.0f;
        DrawTextCentered(ColorName(db, color), panel.x + panel.width * 0.5f, y, 18, w, RAYWHITE);
        y += 28.0f;
        if (with_opacity_) {
            float a = color.a / 255.0f;
            if (slider(1, "Opacidade", TextFormat("%.0f%%", a * 100.0f), a, RAYWHITE)) color.a = ToByte(std::max(0.05f, a));
        }
    } else {
        const int rows = with_opacity_ ? 4 : 3;
        if (in.nav_up) row_ = (row_ + rows - 1) % rows;
        if (in.nav_down) row_ = (row_ + 1) % rows;
        if (page_ == Page::RGB) {
            float r = color.r / 255.0f;
            float g = color.g / 255.0f;
            float b = color.b / 255.0f;
            bool changed = slider(0, "Vermelho", TextFormat("%d", color.r), r, RED);
            changed = slider(1, "Verde", TextFormat("%d", color.g), g, GREEN) || changed;
            changed = slider(2, "Azul", TextFormat("%d", color.b), b, BLUE) || changed;
            if (changed) color = RGBAColor{ToByte(r), ToByte(g), ToByte(b), color.a};
        } else {
            SyncHsv(color);
            float h = hsv_.x / 360.0f;
            bool changed = slider(0, "Matiz", TextFormat("%.0f°", hsv_.x), h, ORANGE);
            changed = slider(1, "Saturação", TextFormat("%.0f%%", hsv_.y * 100.0f), hsv_.y, SKYBLUE) || changed;
            changed = slider(2, "Brilho", TextFormat("%.0f%%", hsv_.z * 100.0f), hsv_.z, RAYWHITE) || changed;
            if (changed) {
                hsv_.x = h * 360.0f;
                const Color c = ColorFromHSV(hsv_.x, hsv_.y, hsv_.z);
                color = RGBAColor{c.r, c.g, c.b, color.a};
                hsv_rgb_ = color;
            }
        }
        if (with_opacity_) {
            float a = color.a / 255.0f;
            if (slider(3, "Opacidade", TextFormat("%.0f%%", a * 100.0f), a, RAYWHITE)) color.a = ToByte(std::max(0.05f, a));
        }
    }

    const float by = panel.y + panel.height - 58.0f;
    const bool keep = DrawInteractiveButton(Rectangle{x, by, w * 0.62f, 44.0f}, in.using_gamepad ? "[A] Usar esta cor" : "Usar esta cor", true, Color{38, 155, 85, 255});
    const bool undo = DrawInteractiveButton(Rectangle{x + w * 0.62f + 10.0f, by, w * 0.38f - 10.0f, 44.0f}, in.using_gamepad ? "[B] Voltar atrás" : "Voltar atrás", false, Color{62, 76, 102, 255});
    if (!fresh_ && (keep || in.confirm)) {
        open_ = false;
        audio.TriggerUiClick();
    } else if (undo || in.cancel) {
        color = before_;
        open_ = false;
        audio.TriggerUiClick();
    }
    fresh_ = false;
}

}  // namespace drag
