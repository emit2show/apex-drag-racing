#include "player_pads.h"

#include "haptics.h"

#ifdef __SWITCH__
#include <switch.h>
#endif

#include <algorithm>
#include <cmath>

#ifdef __SWITCH__
// SDL opens the page of controllers of the console, over the game, whenever a controller joins or changes: with a second
// one the console froze. The linker (--wrap in the Makefile) sends its calls here instead, and nothing opens
extern "C" {
Result __wrap_hidLaShowControllerSupport(HidLaControllerSupportResultInfo*, const HidLaControllerSupportArg*) { return 0; }
Result __wrap_hidLaShowControllerSupportForSystem(HidLaControllerSupportResultInfo*, const HidLaControllerSupportArg*, bool) { return 0; }
}
#endif

namespace drag {

bool PadReading::Anything() const {
    const auto pushed = [](Vector2 v) { return std::abs(v.x) + std::abs(v.y) > 0.6f; };
    return up || down || left || right || a || b || x || y || l || r || zl || zr || brake > 0.3f || gas > 0.3f || pushed(stick) || pushed(right_stick);
}

#ifdef __SWITCH__

namespace {

constexpr HidNpadIdType kIds[9] = {HidNpadIdType_Handheld, HidNpadIdType_No1, HidNpadIdType_No2, HidNpadIdType_No3, HidNpadIdType_No4,
                                   HidNpadIdType_No5, HidNpadIdType_No6, HidNpadIdType_No7, HidNpadIdType_No8};

PadReading Translate(const PadState& pad) {
    const u64 k = padGetButtons(&pad);
    const u32 style = padGetStyleSet(&pad);
    auto on = [k](u64 mask) { return (k & mask) != 0; };
    auto stick = [&pad](unsigned i) {
        const HidAnalogStickState s = padGetStickPos(&pad, i);
        return Vector2{static_cast<float>(s.x) / static_cast<float>(JOYSTICK_MAX), -static_cast<float>(s.y) / static_cast<float>(JOYSTICK_MAX)};
    };
    PadReading p;
    const bool whole = (style & HidNpadStyleSet_NpadFullCtrl) != 0;
    if (!whole && (style & HidNpadStyleTag_NpadJoyRight) != 0) {
        // The rail is up: X went to the right and A to the bottom
        p.sideways = true;
        p.a = on(HidNpadButton_X);
        p.b = on(HidNpadButton_A);
        p.x = on(HidNpadButton_Y);
        p.y = on(HidNpadButton_B);
        p.l = on(HidNpadButton_RightSL);
        p.r = on(HidNpadButton_RightSR);
        p.zl = p.zr = on(HidNpadButton_R | HidNpadButton_ZR);
        const Vector2 s = stick(1);
        p.stick = Vector2{-s.y, s.x};
    } else if (!whole && (style & HidNpadStyleTag_NpadJoyLeft) != 0) {
        p.sideways = true;
        p.a = on(HidNpadButton_Down);
        p.b = on(HidNpadButton_Left);
        p.x = on(HidNpadButton_Right);
        p.y = on(HidNpadButton_Up);
        p.l = on(HidNpadButton_LeftSL);
        p.r = on(HidNpadButton_LeftSR);
        p.zl = p.zr = on(HidNpadButton_L | HidNpadButton_ZL);
        const Vector2 s = stick(0);
        p.stick = Vector2{s.y, -s.x};
    } else {
        p.up = on(HidNpadButton_Up);
        p.down = on(HidNpadButton_Down);
        p.left = on(HidNpadButton_Left);
        p.right = on(HidNpadButton_Right);
        p.a = on(HidNpadButton_A);
        p.b = on(HidNpadButton_B);
        p.x = on(HidNpadButton_X);
        p.y = on(HidNpadButton_Y);
        p.l = on(HidNpadButton_L);
        p.r = on(HidNpadButton_R);
        p.zl = on(HidNpadButton_ZL);
        p.zr = on(HidNpadButton_ZR);
        p.stick = stick(0);
        p.right_stick = stick(1);
    }
    p.plus = on(HidNpadButton_Plus);
    p.minus = on(HidNpadButton_Minus);
    p.brake = p.zl ? 1.0f : 0.0f;
    p.gas = p.zr ? 1.0f : 0.0f;
    return p;
}

}  // namespace

int PlayerPads::Read() {
    static PadState states[9];
    static bool ready = false;
    if (!ready) {
        ready = true;
        for (int i = 0; i < 9; ++i) padInitializeWithMask(&states[i], 1ull << kIds[i]);
    }
    int found = 0;
    for (int i = 0; i < 9; ++i) {
        padUpdate(&states[i]);
        if (!padIsConnected(&states[i]) || found >= kPlayers) continue;
        Haptics::Of(found).SetMotors(static_cast<int>(kIds[i]), static_cast<int>(padGetStyleSet(&states[i])));
        pads_[static_cast<size_t>(found++)] = Translate(states[i]);
    }
    return found;
}

namespace {

bool g_split = false;  // by this game, so that it can be undone

}  // namespace

PlayerPads::Pairing PlayerPads::Now() {
    bool left = false, right = false;
    for (int i = 1; i < 9; ++i) {
        const u32 style = hidGetNpadStyleSet(kIds[i]);
        if ((style & HidNpadStyleTag_NpadJoyDual) != 0) return Pairing::WHOLE;
        left = left || (style & HidNpadStyleTag_NpadJoyLeft) != 0;
        right = right || (style & HidNpadStyleTag_NpadJoyRight) != 0;
    }
    if (left && right) return Pairing::HALVES;
    return (hidGetNpadStyleSet(HidNpadIdType_Handheld) & HidNpadStyleTag_NpadHandheld) != 0 ? Pairing::ON_CONSOLE : Pairing::NONE;
}

bool PlayerPads::Split() {
    // Both halves change hands inside the game. The page of the console for this is never opened: it froze the game
    hidSetNpadJoyHoldType(HidNpadJoyHoldType_Horizontal);
    bool done = false;
    for (int i = 1; i < 9; ++i) {
        if ((hidGetNpadStyleSet(kIds[i]) & HidNpadStyleTag_NpadJoyDual) == 0) continue;
        const bool has_left = (hidGetNpadDeviceType(kIds[i]) & HidDeviceTypeBits_JoyLeft) != 0;
        done = R_SUCCEEDED(hidSetNpadJoyAssignmentModeSingle(kIds[i], has_left ? HidNpadJoyDeviceType_Left : HidNpadJoyDeviceType_Right)) || done;
    }
    g_split = g_split || done;
    return done;
}

bool PlayerPads::Join() {
    int left = 0, right = 0;
    for (int i = 8; i > 0; --i) {
        const u32 style = hidGetNpadStyleSet(kIds[i]);
        if ((style & HidNpadStyleTag_NpadJoyLeft) != 0) left = i;
        if ((style & HidNpadStyleTag_NpadJoyRight) != 0) right = i;
    }
    if (left == 0 || right == 0) return false;
    hidSetNpadJoyAssignmentModeDual(kIds[left]);
    hidSetNpadJoyAssignmentModeDual(kIds[right]);
    g_split = false;
    return R_SUCCEEDED(hidMergeSingleJoyAsDualJoy(kIds[std::min(left, right)], kIds[std::max(left, right)]));
}

void PlayerPads::Leave() {
    for (int i = 0; i < kPlayers; ++i) Haptics::Of(i).SetMotors(-1, 0);
    if (g_split) Join();
}

#else

int PlayerPads::Read() {
    int found = 0;
    for (int i = 0; i < 4 && found < kPlayers; ++i) {
        if (!IsGamepadAvailable(i)) continue;
        auto on = [i](int button) { return IsGamepadButtonDown(i, button); };
        auto axis = [i](int a) { return GetGamepadAxisMovement(i, a); };
        // Triggers rest at -1 or at 0, depending on the system
        auto trigger = [&](int a, int button) {
            const float raw = axis(a);
            return on(button) ? 1.0f : std::clamp(raw < -0.05f ? (raw + 1.0f) * 0.5f : raw, 0.0f, 1.0f);
        };
        PadReading p;
        p.up = on(GAMEPAD_BUTTON_LEFT_FACE_UP);
        p.down = on(GAMEPAD_BUTTON_LEFT_FACE_DOWN);
        p.left = on(GAMEPAD_BUTTON_LEFT_FACE_LEFT);
        p.right = on(GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
        p.a = on(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
        p.b = on(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
        p.x = on(GAMEPAD_BUTTON_RIGHT_FACE_UP);
        p.y = on(GAMEPAD_BUTTON_RIGHT_FACE_LEFT);
        p.l = on(GAMEPAD_BUTTON_LEFT_TRIGGER_1);
        p.r = on(GAMEPAD_BUTTON_RIGHT_TRIGGER_1);
        p.zl = on(GAMEPAD_BUTTON_LEFT_TRIGGER_2);
        p.zr = on(GAMEPAD_BUTTON_RIGHT_TRIGGER_2);
        p.plus = on(GAMEPAD_BUTTON_MIDDLE_RIGHT);
        p.minus = on(GAMEPAD_BUTTON_MIDDLE_LEFT);
        p.brake = trigger(GAMEPAD_AXIS_LEFT_TRIGGER, GAMEPAD_BUTTON_LEFT_TRIGGER_2);
        p.gas = trigger(GAMEPAD_AXIS_RIGHT_TRIGGER, GAMEPAD_BUTTON_RIGHT_TRIGGER_2);
        p.stick = Vector2{axis(GAMEPAD_AXIS_LEFT_X), axis(GAMEPAD_AXIS_LEFT_Y)};
        p.right_stick = Vector2{axis(GAMEPAD_AXIS_RIGHT_X), axis(GAMEPAD_AXIS_RIGHT_Y)};
        pads_[static_cast<size_t>(found++)] = p;
    }
    return found;
}

PlayerPads::Pairing PlayerPads::Now() { return Pairing::NONE; }

bool PlayerPads::Split() { return false; }

bool PlayerPads::Join() { return false; }

void PlayerPads::Leave() {}

#endif

}  // namespace drag
