#pragma once

#include "../core/input_manager.h"
#include "../core/types.h"
#include "../physics/car_class.h"
#include "ui_style.h"
#include <raylib.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// Buttons, sliders and gamepad focus shared by every menu
namespace drag {

// Buttons drawn between Begin() and End() form a window that the gamepad can operate: the D-pad or stick moves the
// focus to the nearest button in that direction and A presses it.
class PadMenu {
public:
    void NewFrame() {
        if (!used_) id_ = 0;
        used_ = false;
    }
    // `straight`: the pages with two columns go along the row or the column first, and only then to what is closer
    void Begin(const InputState& in, int id, int first_focus, bool straight = false) {
        straight_ = straight;
        const bool opened = id_ != id;
        if (opened) {
            id_ = id;
            focus_ = first_focus;
            rects_.clear();
        }
        used_ = true;
        active_ = true;
        press_ = !opened && in.confirm;
        if (!rects_.empty()) {
            focus_ = std::clamp(focus_, 0, static_cast<int>(rects_.size()) - 1);
            if (in.nav_up) Move(0.0f, -1.0f);
            if (in.nav_down) Move(0.0f, 1.0f);
            if (in.nav_left) Move(-1.0f, 0.0f);
            if (in.nav_right) Move(1.0f, 0.0f);
        }
        rects_.clear();
    }
    void End() { active_ = false; }
    bool Active() const { return active_; }
    // Registers a button and tells whether it has the focus
    bool Add(Rectangle r) {
        rects_.push_back(r);
        return static_cast<int>(rects_.size()) - 1 == focus_;
    }
    bool Press() const { return press_; }
    int Focus() const { return focus_; }
    void SetFocus(int i) { focus_ = i; }

private:
    void Move(float dx, float dy) {
        const Rectangle from = rects_[static_cast<size_t>(focus_)];
        const Vector2 c{from.x + from.width * 0.5f, from.y + from.height * 0.5f};
        float best = 1.0e9f;
        for (size_t i = 0; i < rects_.size(); ++i) {
            const Vector2 d{rects_[i].x + rects_[i].width * 0.5f - c.x, rects_[i].y + rects_[i].height * 0.5f - c.y};
            const float ahead = d.x * dx + d.y * dy;
            const float aside = std::abs(d.x * dy) + std::abs(d.y * dx);
            if (ahead < 4.0f) continue;
            const Rectangle& to = rects_[i];
            const bool in_line = dx != 0.0f ? to.y < from.y + from.height && from.y < to.y + to.height : to.x < from.x + from.width && from.x < to.x + to.width;
            // What is right above or below does not count as being to the side of it, and the other way round
            if (!in_line && ahead < aside * 0.15f) continue;
            const float cost = ahead + aside * 0.35f + (straight_ && !in_line ? 600.0f : 0.0f);
            if (cost < best) {
                best = cost;
                focus_ = static_cast<int>(i);
            }
        }
    }

    std::vector<Rectangle> rects_;
    int id_ = 0;
    int focus_ = 0;
    bool active_ = false;
    bool used_ = false;
    bool press_ = false;
    bool straight_ = false;
};

extern PadMenu g_pad_menu;
extern bool g_pointer_blocked;  // the page behind an open window ignores mouse and touch

bool DrawInteractiveButton(Rectangle rect, const char* label, bool selected, Color accent = Color{42, 138, 245, 255});
// The same with a sign before the words
bool DrawSignButton(Rectangle rect, look::Sign sign, const char* label, bool selected, Color accent);
// PerformanceIndex() that remembers the answer of every car it has seen, to be asked for on every frame
int IndexOf(const GameDatabase& db, const OwnedCar& car);
// Letter of the class on its colour and the performance index beside it. Returns the width, 2.55 times the height
float DrawClassBadge(int index, float x, float y, float height);
// Compact metallic badge showing Car Mastery tier (Bronze / Prata / Ouro / Lenda) and goal count. Returns width.
float DrawMasteryBadge(const OwnedCar& car, float x, float y, float height);
bool ButtonHeld(Rectangle rect);  // mouse or finger resting on it
constexpr Rectangle kDuelBox{260.0f, 96.0f, 760.0f, 528.0f};   // where the result of a race between two people is shown

// Every bar of the game: a row of small blocks that light up. `from_right`: it grows to the left. `quiet`: the one that
// loses a comparison
// `empty`: draws the blocks that are off too
void DrawMeter(Rectangle r, float part, Color c, bool from_right = false, bool quiet = false, bool empty = true);
// What is held to change it
void DrawMeterKnob(Rectangle r, float part, bool held);
// How many of a few things are done, one block each
void DrawSteps(Rectangle r, int done, int count, Color c);

bool DrawSliderRow(Rectangle rect, const char* label, const char* value_str, float norm_val, bool selected, float& out_new_norm,
                   Color bar_col = Color{55, 195, 255, 255});
void DrawFocusRow(Rectangle r);  // marks the row that left/right and A act on
uint8_t ToByte(float unit);

}  // namespace drag
