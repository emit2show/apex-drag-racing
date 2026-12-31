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
    s.confirm = EnterPressed() || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE);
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
    s.pause_pressed = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P) || IsKeyPressed(KEY_BACK);

    // Gamepad / Nintendo Switch Joy-Con & Pro Controller
    int gp = -1;
    for (int i = 0; i < 4; ++i) {
        if (IsGamepadAvailable(i)) {
            gp = i;
            break;
        }
    }

    // With two players the controllers are read one by one, further down
    if (versus_.mode != VersusControls::Mode::OFF) gp = -1;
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

        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_LEFT_TRIGGER_1)) s.tab_prev = true;
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_RIGHT_TRIGGER_1)) s.tab_next = true;
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_LEFT_TRIGGER_2)) s.subtab_prev = true;
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_RIGHT_THUMB)) s.zoom_pressed = true;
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
    thumb_.Begin();
    if (race_touch_active_ && touch_mode_) {
        for (int i = 0; i < touch_cnt; ++i) {
            Vector2 tp = GetTouchPosition(i);
            const auto on = [&](int button) { return CheckCollisionPointRec(tp, RaceTouchLayout::Of(button, touch_spots_)); };
            const ThrottleFinger::Move thumb = thumb_.Follow(GetTouchPointId(i), tp, on(RaceTouchLayout::THROTTLE), dt);
            if (thumb.gas) {
                s.throttle = 1.0f;
                s.shift_up_pressed = s.shift_up_pressed || thumb.shift_up;
                s.slide_shift = s.slide_shift || thumb.shifting;
                s.slide_nitro = s.slide_nitro || thumb.nitro;
                s.nitro_held = s.nitro_held || thumb.nitro;
                continue;
            }
            if (on(RaceTouchLayout::BRAKE)) s.brake = 1.0f;
            if (on(RaceTouchLayout::CLUTCH)) s.clutch = 1.0f;
            if (on(RaceTouchLayout::NITRO)) s.nitro_held = true;
            if (on(RaceTouchLayout::SHIFT_UP)) t_up = true;
            if (on(RaceTouchLayout::SHIFT_DOWN)) t_down = true;
            if (on(RaceTouchLayout::STAGE)) t_stage = true;
            if (CheckCollisionPointRec(tp, RaceTouchLayout::Hud())) t_hud = true;
            if (CheckCollisionPointRec(tp, RaceTouchLayout::Pause())) t_pause = true;
        }
    }
    thumb_.End();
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

    if (versus_.mode != VersusControls::Mode::OFF) PollVersus(s, dt);
    state_ = s;
}

void InputManager::PollVersus(InputState& s, float dt) {
    const bool racing = versus_.mode == VersusControls::Mode::RACE;
    s.pads = pads_.Read();
    s.using_gamepad = s.pads > 0;

    // Controllers first; whoever is left has the screen, or the keyboard on the PC
#if defined(__SWITCH__) || defined(__ANDROID__)
    s.seat = {Seat::TOUCH, Seat::TOUCH};
#else
    s.seat = s.pads == 0 ? std::array<Seat, 2>{Seat::KEYS_LEFT, Seat::KEYS_RIGHT} : std::array<Seat, 2>{Seat::KEYS, Seat::KEYS};
#endif
    if (s.pads > 0) s.seat[0] = Seat::PAD_ONE;
    if (s.pads > 1) s.seat[1] = Seat::PAD_TWO;
    if (versus_.swapped) std::swap(s.seat[0], s.seat[1]);

    // A child presses everything he finds: the menus only listen to the other player
    const bool one_child = versus_.kid[0] != versus_.kid[1];
    auto commands = [&](size_t i) { return racing ? !one_child || !versus_.kid[i] : i == (one_child && versus_.kid[0] && s.pads > 1 ? 1u : 0u); };

    auto key = [](int a, int b = 0) { return IsKeyDown(a) || (b != 0 && IsKeyDown(b)); };
    auto tapped = [](int a, int b = 0) { return IsKeyPressed(a) || (b != 0 && IsKeyPressed(b)); };
    for (size_t i = 0; i < 2; ++i) {
        DriverInput& d = s.driver[i];
        d = DriverInput{};
        const bool kid = versus_.kid[i];
        bool pressed = false;
        switch (s.seat[i]) {
            case Seat::PAD_ONE:
            case Seat::PAD_TWO: {
                const size_t at = s.seat[i] == Seat::PAD_ONE ? 0 : 1;
                const PadReading& p = pads_.Pad(static_cast<int>(at));
                const PadReading& o = old_pads_[at];
                const float push = std::clamp(-p.stick.y * 1.1f, 0.0f, 1.0f);
                pressed = p.Anything();
                if (p.sideways) {
                    d.throttle = p.a ? 1.0f : (push > 0.15f ? push : 0.0f);
                    d.brake = p.b ? 1.0f : 0.0f;
                    d.shift_up = p.r && !o.r;
                    d.shift_down = p.y && !o.y;
                } else {
                    const float right_push = std::clamp((-p.right_stick.y - 0.12f) / 0.80f, 0.0f, 1.0f);
                    d.throttle = std::max({p.gas, push > 0.15f ? push : 0.0f, right_push});
                    d.brake = p.brake;
                    d.shift_up = (p.r && !o.r) || (p.a && !o.a);
                    d.shift_down = (p.b && !o.b) || (p.y && !o.y);
                }
                d.clutch = p.l ? 1.0f : 0.0f;
                d.nitro = p.x;

                const int across = p.right || p.stick.x > 0.55f ? 1 : (p.left || p.stick.x < -0.55f ? -1 : 0);
                const int down = p.down || p.stick.y > 0.55f ? 1 : (p.up || p.stick.y < -0.55f ? -1 : 0);
                const int was_across = o.right || o.stick.x > 0.55f ? 1 : (o.left || o.stick.x < -0.55f ? -1 : 0);
                const int was_down = o.down || o.stick.y > 0.55f ? 1 : (o.up || o.stick.y < -0.55f ? -1 : 0);
                // A direction that is held repeats
                float& wait = menu_repeat_[at];
                bool fire = (across != 0 && across != was_across) || (down != 0 && down != was_down);
                if (fire) wait = 0.32f;
                else if (across != 0 || down != 0) {
                    wait -= dt;
                    if (wait <= 0.0f) {
                        fire = true;
                        wait = 0.12f;
                    }
                }
                if (commands(i)) {
                    if (fire) {
                        s.nav_right = s.nav_right || across > 0;
                        s.nav_left = s.nav_left || across < 0;
                        s.nav_down = s.nav_down || down > 0;
                        s.nav_up = s.nav_up || down < 0;
                    }
                    s.confirm = s.confirm || (p.a && !o.a);
                    s.cancel = s.cancel || (p.b && !o.b);
                    s.x_pressed = s.x_pressed || (p.x && !o.x);
                    s.y_pressed = s.y_pressed || (p.y && !o.y);
                    s.plus_pressed = s.plus_pressed || (p.plus && !o.plus);
                    s.pause_pressed = s.pause_pressed || (p.plus && !o.plus) || (p.sideways && p.minus && !o.minus);
                } else if (fire) {
                    d.next_car = across > 0;
                    d.prev_car = across < 0;
                }
                break;
            }
            case Seat::TOUCH: {
                if (!racing) break;
                bool up = false, down = false, slid = false;
                versus_thumbs_[i].Begin();
                for (int t = 0; t < GetTouchPointCount(); ++t) {
                    const Vector2 at = GetTouchPosition(t);
                    if (CheckCollisionPointRec(at, VersusTouchLayout::Pause(versus_.kid))) continue;
                    const bool mine = (at.y >= VersusTouchLayout::kHalf) == (i == 1);
                    auto on = [&](int button) { return CheckCollisionPointRec(at, VersusTouchLayout::Of(static_cast<int>(i), button)); };
                    pressed = pressed || mine;
                    const ThrottleFinger::Move thumb = versus_thumbs_[i].Follow(GetTouchPointId(t), at, on(VersusTouchLayout::THROTTLE), dt);
                    if (thumb.gas) {
                        d.throttle = 1.0f;
                        d.nitro = d.nitro || thumb.nitro;
                        slid = slid || thumb.shift_up;
                        continue;
                    }
                    if (on(VersusTouchLayout::BRAKE)) d.brake = 1.0f;
                    if (on(VersusTouchLayout::CLUTCH)) d.clutch = 1.0f;
                    if (on(VersusTouchLayout::NITRO)) d.nitro = true;
                    up = up || on(VersusTouchLayout::SHIFT_UP);
                    down = down || on(VersusTouchLayout::SHIFT_DOWN);
                }
                versus_thumbs_[i].End();
                d.shift_up = slid || (up && !old_touch_[i][0]);
                d.shift_down = down && !old_touch_[i][1];
                old_touch_[i] = {up, down};
                break;
            }
            case Seat::KEYS:
                d.throttle = key(KEY_W, KEY_UP) ? 1.0f : 0.0f;
                d.brake = key(KEY_S, KEY_DOWN) ? 1.0f : 0.0f;
                d.clutch = key(KEY_LEFT_SHIFT, KEY_RIGHT_SHIFT) ? 1.0f : 0.0f;
                d.shift_up = tapped(KEY_E, KEY_RIGHT);
                d.shift_down = tapped(KEY_Q, KEY_LEFT);
                d.nitro = key(KEY_N, KEY_RIGHT_CONTROL);
                pressed = key(KEY_W, KEY_UP) || key(KEY_SPACE, KEY_ENTER) || key(KEY_E, KEY_RIGHT) || key(KEY_S, KEY_DOWN) || key(KEY_A, KEY_LEFT) || key(KEY_D, KEY_Q);
                break;
            case Seat::KEYS_LEFT:
                d.throttle = key(KEY_W) ? 1.0f : 0.0f;
                d.brake = key(KEY_S) ? 1.0f : 0.0f;
                d.clutch = key(KEY_LEFT_SHIFT) ? 1.0f : 0.0f;
                d.shift_up = tapped(KEY_E);
                d.shift_down = tapped(KEY_Q);
                d.nitro = key(KEY_X, KEY_N);
                pressed = key(KEY_W, KEY_SPACE) || key(KEY_A, KEY_S) || key(KEY_D, KEY_E) || key(KEY_Q);
                break;
            case Seat::KEYS_RIGHT:
                d.throttle = key(KEY_UP) ? 1.0f : 0.0f;
                d.brake = key(KEY_DOWN) ? 1.0f : 0.0f;
                d.clutch = key(KEY_RIGHT_SHIFT) ? 1.0f : 0.0f;
                d.shift_up = tapped(KEY_RIGHT);
                d.shift_down = tapped(KEY_LEFT);
                d.nitro = key(KEY_RIGHT_CONTROL, KEY_KP_0);
                pressed = key(KEY_UP, KEY_DOWN) || key(KEY_LEFT, KEY_RIGHT) || key(KEY_ENTER);
                break;
        }
        if (kid && racing) {
            const float all = pressed ? 1.0f : 0.0f;
            d = DriverInput{};
            d.throttle = all;
        }
        ramp_[i] = d.throttle > ramp_[i] ? std::min(d.throttle, ramp_[i] + dt / 0.16f) : d.throttle;
        d.throttle = ramp_[i];
    }
    if (racing) {
        bool pause = false;
        for (int t = 0; t < GetTouchPointCount(); ++t) pause = pause || CheckCollisionPointRec(GetTouchPosition(t), VersusTouchLayout::Pause(versus_.kid));
        if (pause && !old_pause_) s.pause_pressed = true;
        old_pause_ = pause;
    }
    for (int i = 0; i < 2; ++i) old_pads_[static_cast<size_t>(i)] = i < s.pads ? pads_.Pad(i) : PadReading{};
}

}  // namespace drag
