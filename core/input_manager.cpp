#include "input_manager.h"

#include <algorithm>
#include <cmath>

namespace drag {

namespace {

float NormalizeTriggerAxis(float raw) {
    // Raylib gamepad trigger axes typically report [-1..+1] (resting -1) or [0..1] depending on backend/libnx.
    if (raw < -0.05f) {
        return std::clamp((raw + 1.0f) * 0.5f, 0.0f, 1.0f);
    }
    return std::clamp(raw, 0.0f, 1.0f);
}

}  // namespace

void InputManager::Poll(float dt) {
    InputState s{};

    // Keyboard driving inputs
    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) s.throttle = 1.0f;
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) s.brake = 1.0f;
    if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT) || IsKeyDown(KEY_C)) s.clutch = 1.0f;

    s.shift_up_pressed = IsKeyPressed(KEY_E) || IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_RIGHT);
    s.shift_down_pressed = IsKeyPressed(KEY_Q) || IsKeyPressed(KEY_LEFT_CONTROL) || IsKeyPressed(KEY_LEFT);
    s.nitro_held = IsKeyDown(KEY_N) || IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_X);
    s.hud_cycle_pressed = IsKeyPressed(KEY_H) || IsKeyPressed(KEY_TAB);

    // Keyboard menu navigation
    s.nav_up = IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W);
    s.nav_down = IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S);
    s.nav_left = IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A);
    s.nav_right = IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D);
    s.tab_prev = IsKeyPressed(KEY_Q) || IsKeyPressed(KEY_PAGE_UP);
    s.tab_next = IsKeyPressed(KEY_E) || IsKeyPressed(KEY_PAGE_DOWN);
    s.subtab_prev = IsKeyPressed(KEY_Z) || IsKeyPressed(KEY_ONE);
    s.subtab_next = IsKeyPressed(KEY_C) || IsKeyPressed(KEY_THREE);
    s.confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE);
    s.cancel = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) || IsKeyPressed(KEY_BACK);
    s.special_action = IsKeyPressed(KEY_F) || IsKeyPressed(KEY_X);
    s.x_pressed = IsKeyPressed(KEY_X);
    s.y_pressed = IsKeyPressed(KEY_F) || IsKeyPressed(KEY_DELETE);
    auto axis = [](int neg, int pos) { return (IsKeyDown(pos) ? 1.0f : 0.0f) - (IsKeyDown(neg) ? 1.0f : 0.0f); };
    s.left_stick = Vector2{axis(KEY_A, KEY_D), axis(KEY_W, KEY_S)};
    s.right_stick = Vector2{axis(KEY_J, KEY_L), axis(KEY_I, KEY_K)};
    s.l_held = IsKeyDown(KEY_Q);
    s.r_held = IsKeyDown(KEY_E);
    s.zl_held = IsKeyDown(KEY_Z);
    s.zr_held = IsKeyDown(KEY_C);
    s.plus_pressed = IsKeyPressed(KEY_P) || IsKeyPressed(KEY_KP_ADD);
    s.minus_pressed = IsKeyPressed(KEY_O) || IsKeyPressed(KEY_KP_SUBTRACT);
    s.stick_pressed = IsKeyPressed(KEY_V);
    s.pause_pressed = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P) || IsKeyPressed(KEY_BACK);

    // Gamepad / Nintendo Switch Joy-Con & Pro Controller
    int gp = -1;
    for (int i = 0; i < 4; ++i) {
        if (IsGamepadAvailable(i)) {
            gp = i;
            break;
        }
    }

    if (gp >= 0) {
        s.using_gamepad = true;

        float zr_axis = NormalizeTriggerAxis(GetGamepadAxisMovement(gp, GAMEPAD_AXIS_RIGHT_TRIGGER));
        float zl_axis = NormalizeTriggerAxis(GetGamepadAxisMovement(gp, GAMEPAD_AXIS_LEFT_TRIGGER));

        if (IsGamepadButtonDown(gp, GAMEPAD_BUTTON_RIGHT_TRIGGER_2)) zr_axis = 1.0f;
        if (IsGamepadButtonDown(gp, GAMEPAD_BUTTON_LEFT_TRIGGER_2)) zl_axis = 1.0f;

        s.throttle = std::max(s.throttle, zr_axis);
        s.brake = std::max(s.brake, zl_axis);

        // The Switch triggers are on/off: the right stick gives a true analogue throttle
        const float ry = -GetGamepadAxisMovement(gp, GAMEPAD_AXIS_RIGHT_Y);
        if (ry > 0.12f) s.throttle = std::max(s.throttle, std::clamp((ry - 0.12f) / 0.80f, 0.0f, 1.0f));

        // L bumper = Clutch (Embraiagem)
        if (IsGamepadButtonDown(gp, GAMEPAD_BUTTON_LEFT_TRIGGER_1)) {
            s.clutch = 1.0f;
        }

        // R bumper or A (FACE_RIGHT on Switch / FACE_DOWN on Xbox—support R bumper + Right/Down face ergonomically)
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_RIGHT_TRIGGER_1) ||
            IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) {
            s.shift_up_pressed = true;
        }
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_RIGHT_FACE_DOWN) ||
            IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) {
            s.shift_down_pressed = true;
        }

        // X (TOP face button) dedicated for Nitro
        if (IsGamepadButtonDown(gp, GAMEPAD_BUTTON_RIGHT_FACE_UP)) {
            s.nitro_held = true;
        }

        // Minus button cycles HUD style
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_MIDDLE_LEFT)) {
            s.hud_cycle_pressed = true;
            s.minus_pressed = true;
        }

        // Plus button pauses / starts race
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_MIDDLE_RIGHT)) {
            s.pause_pressed = true;
            s.plus_pressed = true;
        }

        // Menu navigation via D-Pad & Left Stick: a held direction repeats, so sliders can be swept
        float lx = GetGamepadAxisMovement(gp, GAMEPAD_AXIS_LEFT_X);
        float ly = GetGamepadAxisMovement(gp, GAMEPAD_AXIS_LEFT_Y);
        int sx = (lx > 0.55f) ? 1 : ((lx < -0.55f) ? -1 : 0);
        int sy = (ly > 0.55f) ? 1 : ((ly < -0.55f) ? -1 : 0);
        if (IsGamepadButtonDown(gp, GAMEPAD_BUTTON_LEFT_FACE_LEFT)) sx = -1;
        if (IsGamepadButtonDown(gp, GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) sx = 1;
        if (IsGamepadButtonDown(gp, GAMEPAD_BUTTON_LEFT_FACE_UP)) sy = -1;
        if (IsGamepadButtonDown(gp, GAMEPAD_BUTTON_LEFT_FACE_DOWN)) sy = 1;

        if (sx != 0) {
            if (sx != last_stick_x_) {
                if (sx > 0) s.nav_right = true;
                else s.nav_left = true;
                repeat_timer_x_ = 0.28f;
            } else {
                repeat_timer_x_ -= dt;
                if (repeat_timer_x_ <= 0.0f) {
                    if (sx > 0) s.nav_right = true;
                    else s.nav_left = true;
                    repeat_timer_x_ = 0.09f;
                }
            }
        } else {
            repeat_timer_x_ = 0.0f;
        }
        last_stick_x_ = sx;

        if (sy != 0) {
            if (sy != last_stick_y_) {
                if (sy > 0) s.nav_down = true;
                else s.nav_up = true;
                repeat_timer_y_ = 0.28f;
            } else {
                repeat_timer_y_ -= dt;
                if (repeat_timer_y_ <= 0.0f) {
                    if (sy > 0) s.nav_down = true;
                    else s.nav_up = true;
                    repeat_timer_y_ = 0.09f;
                }
            }
        } else {
            repeat_timer_y_ = 0.0f;
        }
        last_stick_y_ = sy;

        // Switch A (RIGHT_FACE_RIGHT) or Xbox A (RIGHT_FACE_DOWN when not cancelling):
        // On Switch layout: A = RIGHT_FACE_RIGHT (Confirm), B = RIGHT_FACE_DOWN (Back), X = RIGHT_FACE_UP (Special)
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) s.confirm = true;
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)) s.cancel = true;
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_RIGHT_FACE_UP) ||
            IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) {
            s.special_action = true;
        }

        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_RIGHT_FACE_UP)) s.x_pressed = true;
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) s.y_pressed = true;

        auto stick = [&](int ax, int ay) {
            Vector2 v{GetGamepadAxisMovement(gp, ax), GetGamepadAxisMovement(gp, ay)};
            const float len = std::sqrt(v.x * v.x + v.y * v.y);
            if (len < 0.16f) return Vector2{0.0f, 0.0f};
            const float k = std::min(1.0f, (len - 0.16f) / 0.80f) / len;
            return Vector2{v.x * k, v.y * k};
        };
        const Vector2 ls = stick(GAMEPAD_AXIS_LEFT_X, GAMEPAD_AXIS_LEFT_Y);
        const Vector2 rs = stick(GAMEPAD_AXIS_RIGHT_X, GAMEPAD_AXIS_RIGHT_Y);
        // The triggers of the Switch are only on or off: the left stick feeds the throttle in little by little
        if (race_touch_active_) s.throttle = std::max(s.throttle, std::clamp(-ls.y * 1.1f, 0.0f, 1.0f));
        s.left_stick = Vector2{s.left_stick.x + ls.x, s.left_stick.y + ls.y};
        s.right_stick = Vector2{s.right_stick.x + rs.x, s.right_stick.y + rs.y};
        s.l_held = s.l_held || IsGamepadButtonDown(gp, GAMEPAD_BUTTON_LEFT_TRIGGER_1);
        s.r_held = s.r_held || IsGamepadButtonDown(gp, GAMEPAD_BUTTON_RIGHT_TRIGGER_1);
        s.zl_held = s.zl_held || zl_axis > 0.4f;
        s.zr_held = s.zr_held || zr_axis > 0.4f;

        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_LEFT_THUMB) || IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_RIGHT_THUMB)) s.stick_pressed = true;
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_LEFT_TRIGGER_1)) s.tab_prev = true;
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_RIGHT_TRIGGER_1)) s.tab_next = true;
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_LEFT_TRIGGER_2)) s.subtab_prev = true;
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_RIGHT_TRIGGER_2)) s.subtab_next = true;
    }

    // Fingers or gamepad: whatever was used last. The screen keeps reporting an old touch now and then, so a touch only
    // counts when it starts or moves
    const int touch_cnt = GetTouchPointCount();
    const Vector2 finger = touch_cnt > 0 ? GetTouchPosition(0) : Vector2{0.0f, 0.0f};
    const bool touched = touch_cnt > last_touch_count_ || (touch_cnt > 0 && std::abs(finger.x - last_finger_.x) + std::abs(finger.y - last_finger_.y) > 2.0f);
    last_touch_count_ = touch_cnt;
    last_finger_ = finger;
    bool pad_used = false;
    if (gp >= 0) {
        for (int b = GAMEPAD_BUTTON_LEFT_FACE_UP; b <= GAMEPAD_BUTTON_RIGHT_THUMB; ++b) pad_used = pad_used || IsGamepadButtonPressed(gp, b);
        for (int a = GAMEPAD_AXIS_LEFT_X; a <= GAMEPAD_AXIS_RIGHT_Y; ++a) pad_used = pad_used || std::abs(GetGamepadAxisMovement(gp, a)) > 0.5f;
    }
    if (touched) touch_mode_ = true;
    else if (pad_used) touch_mode_ = false;
#ifdef __ANDROID__
    if (gp < 0) touch_mode_ = true;
    // The finger is gone: without this the last button touched would stay lit
    if (touch_cnt == 0 && !IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) SetMousePosition(-1000, -1000);
#endif
    s.using_touch = touch_mode_;

    bool t_up = false, t_down = false, t_stage = false, t_hud = false, t_pause = false;
    if (race_touch_active_ && touch_mode_) {
        for (int i = 0; i < touch_cnt; ++i) {
            Vector2 tp = GetTouchPosition(i);
            const auto on = [&](int button) { return CheckCollisionPointRec(tp, RaceTouchLayout::Of(button, touch_spots_)); };
            if (on(RaceTouchLayout::THROTTLE)) s.throttle = 1.0f;
            if (on(RaceTouchLayout::BRAKE)) s.brake = 1.0f;
            if (on(RaceTouchLayout::CLUTCH)) s.clutch = 1.0f;
            if (on(RaceTouchLayout::NITRO)) s.nitro_held = true;
            if (on(RaceTouchLayout::SHIFT_UP)) t_up = true;
            if (on(RaceTouchLayout::SHIFT_DOWN)) t_down = true;
            if (on(RaceTouchLayout::STAGE)) t_stage = true;
            if (CheckCollisionPointRec(tp, RaceTouchLayout::kHud)) t_hud = true;
            if (CheckCollisionPointRec(tp, RaceTouchLayout::kPause)) t_pause = true;
        }
    }
    if (t_up && !prev_touch_shift_up_) s.shift_up_pressed = true;
    if (t_down && !prev_touch_shift_down_) s.shift_down_pressed = true;
    if (t_stage && !prev_touch_stage_) s.stage_pressed = true;
    if (t_hud && !prev_touch_hud_) s.hud_cycle_pressed = true;
    if (t_pause && !prev_touch_pause_) s.pause_pressed = true;

    prev_touch_shift_up_ = t_up;
    prev_touch_shift_down_ = t_down;
    prev_touch_stage_ = t_stage;
    prev_touch_hud_ = t_hud;
    prev_touch_pause_ = t_pause;

    // A foot needs a moment to reach the floor, a button does not
    if (s.throttle > throttle_ramp_) throttle_ramp_ = std::min(s.throttle, throttle_ramp_ + dt / 0.16f);
    else throttle_ramp_ = s.throttle;
    s.throttle = throttle_ramp_;

    state_ = s;
}

}  // namespace drag
