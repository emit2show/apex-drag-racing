#pragma once

#include "throttle_finger.h"
#include "player_pads.h"
#include "types.h"
#include "video.h"
#include <raylib.h>
#include <array>

namespace drag {

// What one of two players is doing, and what he drives with
struct DriverInput {
    float throttle = 0.0f;
    float brake = 0.0f;
    float clutch = 0.0f;
    bool nitro = false;
    bool shift_up = false;        // just pressed
    bool shift_down = false;
    bool prev_car = false;        // choosing his car with his own controller
    bool next_car = false;
};

enum class Seat : int { PAD_ONE, PAD_TWO, TOUCH, KEYS, KEYS_LEFT, KEYS_RIGHT };

struct InputState {
    // Driving analog/continuous [0..1]
    float throttle = 0.0f;
    float brake = 0.0f;
    float clutch = 0.0f;

    // Driving triggers/buttons
    bool shift_up_pressed = false;
    bool shift_down_pressed = false;
    bool nitro_held = false;
    bool hud_cycle_pressed = false;

    // Menu navigation
    bool nav_up = false;
    bool nav_down = false;
    bool nav_left = false;
    bool nav_right = false;
    bool tab_prev = false;
    bool tab_next = false;
    bool subtab_prev = false;
    bool subtab_next = false;
    bool confirm = false;
    bool cancel = false;
    bool special_action = false;  // X / Y / Space for secondary action (e.g., Pink Slips toggle / Dyno pull)
    bool pause_pressed = false;
    bool x_pressed = false;       // the two halves of special_action, for screens that need both
    bool y_pressed = false;
    bool plus_pressed = false;    // [+]: main action of the current screen (pay and install, change gearbox)
    bool minus_pressed = false;   // [-]: secondary list or reset
    bool stage_pressed = false;
    bool zoom_pressed = false;    // click of the right stick (R3): next step of the zoom on the car

    // Held controls, for direct manipulation (vinyl editor)
    Vector2 left_stick{0.0f, 0.0f};
    Vector2 right_stick{0.0f, 0.0f};
    bool l_held = false;
    bool r_held = false;
    bool zl_held = false;
    bool zr_held = false;

    bool using_gamepad = false;
    bool using_touch = false;
    bool slide_shift = false;       // the thumb went from the throttle to the left, and did not come back yet
    bool slide_nitro = false;

    // Races for two players
    std::array<DriverInput, 2> driver{};
    std::array<Seat, 2> seat{Seat::KEYS_LEFT, Seat::KEYS_RIGHT};
    int pads = 0;

    // Copy without menu actions, for the page behind an open window
    InputState WithoutMenu() const {
        InputState s = *this;
        s.nav_up = s.nav_down = s.nav_left = s.nav_right = false;
        s.tab_prev = s.tab_next = s.subtab_prev = s.subtab_next = false;
        s.confirm = s.cancel = s.special_action = s.x_pressed = s.y_pressed = false;
        s.pause_pressed = s.plus_pressed = s.minus_pressed = s.hud_cycle_pressed = false;
        return s;
    }
};

struct RaceTouchLayout {
    enum Button : int { SHIFT_DOWN = 0, STAGE, BRAKE, CLUTCH, NITRO, SHIFT_UP, THROTTLE };
    static constexpr Rectangle kShiftDown{18.0f, 336.0f, 136.0f, 84.0f};
    static constexpr Rectangle kStage{164.0f, 336.0f, 136.0f, 84.0f};
    static constexpr Rectangle kBrake{18.0f, 430.0f, 136.0f, 88.0f};
    static constexpr Rectangle kClutch{164.0f, 430.0f, 136.0f, 88.0f};

    static constexpr Rectangle kNitro{1118.0f, 250.0f, 144.0f, 84.0f};
    static constexpr Rectangle kShiftUp{964.0f, 344.0f, 144.0f, 108.0f};
    static constexpr Rectangle kThrottle{1118.0f, 344.0f, 144.0f, 108.0f};

    // Where a button is for this player: moved, made larger or smaller, and never off the screen
    static Rectangle Of(int button, const std::array<TouchSpot, kTouchButtons>& spots) { return Spread(Kept(button, spots), Video::Width()); }
    static Rectangle Hud() { return Spread(Rectangle{1052.0f, 58.0f, 98.0f, 34.0f}, Video::Width()); }
    static Rectangle Pause() { return Spread(Rectangle{1160.0f, 58.0f, 102.0f, 34.0f}, Video::Width()); }

    // The same on a screen of 1280 points, which is how it is saved
    static Rectangle Kept(int button, const std::array<TouchSpot, kTouchButtons>& spots) {
        static constexpr Rectangle kPlaces[kTouchButtons] = {kShiftDown, kStage, kBrake, kClutch, kNitro, kShiftUp, kThrottle};
        const Rectangle& b = kPlaces[button];
        const TouchSpot& s = spots[static_cast<size_t>(button)];
        const float w = b.width * s.scale;
        const float h = b.height * s.scale;
        const float x = b.x + (b.width - w) * 0.5f + s.dx;
        const float y = b.y + (b.height - h) * 0.5f + s.dy;
        return Rectangle{x < 4.0f ? 4.0f : (x > 1276.0f - w ? 1276.0f - w : x), y < 60.0f ? 60.0f : (y > 716.0f - h ? 716.0f - h : y), w, h};
    }
};

// The same for two people on one screen: each one has half of it, and a child has all of his half to press
struct VersusTouchLayout {
    static constexpr float kHalf = 360.0f;
    enum Button : int { SHIFT_DOWN = 0, NITRO, BRAKE, CLUTCH, SHIFT_UP, THROTTLE, COUNT };
    static Rectangle Of(int player, int button) {
        static constexpr Rectangle kPlaces[COUNT] = {{18.0f, 184.0f, 130.0f, 74.0f}, {158.0f, 184.0f, 130.0f, 74.0f}, {18.0f, 268.0f, 130.0f, 74.0f},
                                                     {158.0f, 268.0f, 130.0f, 74.0f}, {966.0f, 214.0f, 142.0f, 128.0f}, {1118.0f, 214.0f, 144.0f, 128.0f}};
        Rectangle r = kPlaces[button];
        if (player == 1) r.y += kHalf;
        return Spread(r, Video::Width());
    }
    // In the corner of whoever is not a child, away from the pedals
    static Rectangle Pause(const std::array<bool, 2>& kid) { return Spread(Rectangle{1150.0f, kid[0] && !kid[1] ? 388.0f : 10.0f, 112.0f, 40.0f}, Video::Width()); }
};

// How the input is shared between two players
struct VersusControls {
    enum class Mode : int { OFF, MENU, RACE };
    Mode mode = Mode::OFF;
    std::array<bool, 2> kid{};
    bool swapped = false;         // the controllers change hands
};

class InputManager {
public:
    void SetVersus(const VersusControls& v) { versus_ = v; }
    void Poll(float dt);
    const InputState& State() const { return state_; }
    void SetRaceTouchActive(bool active) { race_touch_active_ = active; }
    void SetTouchSpots(const std::array<TouchSpot, kTouchButtons>& spots) { touch_spots_ = spots; }

private:
    void PollVersus(InputState& s, float dt);

    VersusControls versus_;
    PlayerPads pads_;
    std::array<PadReading, 2> old_pads_{};
    std::array<float, 2> ramp_{};
    std::array<std::array<bool, 2>, 2> old_touch_{};   // both changes of gear of both players
    bool old_pause_ = false;
    std::array<float, 2> menu_repeat_{};
    InputState state_{};
    float repeat_timer_x_ = 0.0f;
    float repeat_timer_y_ = 0.0f;
    float throttle_ramp_ = 0.0f;
    int last_stick_x_ = 0;
    int last_stick_y_ = 0;
    std::array<TouchSpot, kTouchButtons> touch_spots_{};
    ThrottleFinger thumb_;
    std::array<ThrottleFinger, 2> versus_thumbs_;
    bool race_touch_active_ = false;
    bool touch_mode_ = false;       // the last thing used was the screen, not the gamepad
    int last_touch_count_ = 0;
    Vector2 last_finger_{0.0f, 0.0f};
    bool prev_touch_shift_up_ = false;
    bool prev_touch_shift_down_ = false;
    bool prev_touch_stage_ = false;
    bool prev_touch_hud_ = false;
    bool prev_touch_pause_ = false;
};

}  // namespace drag
