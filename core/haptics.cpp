#include "haptics.h"

#ifdef __SWITCH__
#include <switch.h>
#endif
#ifdef __ANDROID__
#include "jni_scope.h"
#endif
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace drag {

#ifdef __SWITCH__
namespace {

// Both halves of the console held in the hands, a pair of Joy-Con and a Pro Controller
struct Motors {
    HidVibrationDeviceHandle handles[2];
    HidNpadIdType id;
    HidNpadStyleTag style;
};
Motors g_motors[3] = {{{}, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld}, {{}, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual}, {{}, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey}};

}  // namespace
#endif

Haptics& Haptics::Of(int player) {
    static Haptics both[2];
    both[1].player_ = 1;
    return both[player == 1 ? 1 : 0];
}

void Haptics::SetMotors([[maybe_unused]] int controller, [[maybe_unused]] int style) {
#ifdef __SWITCH__
    if (controller == controller_ && style == style_) return;
    Send(0.0f, 0.0f);
    controller_ = controller;
    style_ = style;
    ready_ = false;
#endif
}

void Haptics::SetEnabled(bool on) {
    if (enabled_ && !on) Send(0.0f, 0.0f);
    enabled_ = on;
}

void Haptics::Pulse(float strength, float seconds) {
    if (pulse_left_ > 0.0f && strength < pulse_ * pulse_left_ / pulse_sec_) return;
    pulse_ = std::clamp(strength, 0.0f, 1.0f);
    pulse_sec_ = pulse_left_ = std::max(0.02f, seconds);
}

void Haptics::Rumble(float strength) { rumble_ = std::max(rumble_, std::clamp(strength, 0.0f, 1.0f)); }

void Haptics::Feel(float low, float low_hz, float high, float high_hz) {
    feel_[0] = std::clamp(low, 0.0f, 1.0f);
    feel_[1] = std::clamp(low_hz, 41.0f, 626.0f);
    feel_[2] = std::clamp(high, 0.0f, 1.0f);
    feel_[3] = std::clamp(high_hz, 82.0f, 1252.0f);
    feeling_ = low > 0.01f || high > 0.01f;
}

void Haptics::Update(float dt) {
    const bool feeling = std::exchange(feeling_, false);
    if (feeling && enabled_ && pulse_left_ <= 0.0f && rumble_ <= 0.0f) {
        felt_ = true;
#ifdef __ANDROID__
        // One motor that takes a while: only the pushes, each one when it starts
        wait_ -= dt;
        const float push = std::max(feel_[0], feel_[2] * 0.4f);
        const bool rises = push > sent_low_ + 0.10f;
        sent_low_ = rises ? push : std::max(0.0f, std::min(sent_low_, push + 0.05f));
        if (rises && wait_ <= 0.0f && push > 0.22f) {
            wait_ = 0.06f;
            const float seen = sent_low_;
            Send(push, 0.0f);
            sent_low_ = seen;
        }
#else
        Send(feel_[0], feel_[2], feel_[1], feel_[3]);
#endif
        return;
    }
    if (std::exchange(felt_, false)) Send(0.0f, 0.0f);
    const float knock = pulse_left_ > 0.0f ? pulse_ * (0.4f + 0.6f * pulse_left_ / pulse_sec_) : 0.0f;
    pulse_left_ = std::max(0.0f, pulse_left_ - dt);
    const float shake = rumble_;
    rumble_ = 0.0f;
    if (!enabled_) return;
#if defined(__SWITCH__) || defined(__ANDROID__)
    // The motors take a while to follow: telling them something new every frame only makes them stutter
    wait_ -= dt;
    const float low = std::max(knock, shake * 0.7f);
    const float high = std::max(knock * 0.6f, shake);
    const bool start = low > sent_low_ + 0.25f;
    const bool stop = low <= 0.02f && high <= 0.02f && (sent_low_ > 0.0f || sent_high_ > 0.0f);
    if (!start && !stop && (wait_ > 0.0f || (low <= 0.02f && high <= 0.02f))) return;
    wait_ = 0.05f;
    Send(stop ? 0.0f : low, stop ? 0.0f : high);
#else
    Send(knock, shake);
#endif
}

void Haptics::Send(float low, float high, [[maybe_unused]] float low_hz, [[maybe_unused]] float high_hz) {
    sent_low_ = low;
    sent_high_ = high;
#ifdef __SWITCH__
    if (player_ == 1 && controller_ < 0) return;
    if (controller_ >= 0) {
        // One controller and no other: half a pair has a single motor
        static HidVibrationDeviceHandle own[2][2];
        constexpr HidNpadStyleTag kTags[5] = {HidNpadStyleTag_NpadFullKey, HidNpadStyleTag_NpadHandheld, HidNpadStyleTag_NpadJoyDual, HidNpadStyleTag_NpadJoyLeft, HidNpadStyleTag_NpadJoyRight};
        const HidNpadStyleTag* const tag = std::find_if(std::begin(kTags), std::end(kTags), [this](HidNpadStyleTag t) { return (style_ & static_cast<int>(t)) != 0; });
        if (tag == std::end(kTags)) return;
        const s32 motors = tag >= kTags + 3 ? 1 : 2;
        if (!ready_) {
            ready_ = true;
            hidInitializeVibrationDevices(own[player_], motors, static_cast<HidNpadIdType>(controller_), *tag);
        }
        const HidVibrationValue v{low * 0.65f, low_hz, high * 0.40f, high_hz};
        const HidVibrationValue pair[2] = {v, v};
        hidSendVibrationValues(own[player_], pair, motors);
        return;
    }
    if (!ready_) {
        ready_ = true;
        for (Motors& m : g_motors) hidInitializeVibrationDevices(m.handles, 2, m.id, m.style);
    }
    HidVibrationValue v{};
    v.amp_low = low * 0.65f;
    v.freq_low = low_hz;
    v.amp_high = high * 0.40f;
    v.freq_high = high_hz;
    const HidVibrationValue both[2] = {v, v};
    for (const Motors& m : g_motors) hidSendVibrationValues(m.handles, both, 2);
#endif
#ifdef __ANDROID__
    if (player_ == 1) return;  // there is only one motor, and it is in the hands of both
    // Steady shakes are sent again before they run out
    const float strength = std::max(low, high);
    const JniScope jni;
    jobject motor = jni.Ok() ? jni.Service("vibrator") : nullptr;
    if (motor == nullptr) return;
    if (strength <= 0.02f) {
        jni->CallVoidMethod(motor, jni.Method("android/os/Vibrator", "cancel", "()V"));
        return;
    }
    jclass effects = jni->FindClass("android/os/VibrationEffect");
    const jint amplitude = std::clamp(static_cast<jint>(std::lround(strength * 255.0f)), 1, 255);
    jobject effect = jni->CallStaticObjectMethod(effects, jni->GetStaticMethodID(effects, "createOneShot", "(JI)Landroid/os/VibrationEffect;"), static_cast<jlong>(80), amplitude);
    if (jni.Failed() || effect == nullptr) return;
    jni->CallVoidMethod(motor, jni.Method("android/os/Vibrator", "vibrate", "(Landroid/os/VibrationEffect;)V"), effect);
#endif
#ifdef _WIN32
    // Every Windows has XInput, but not the same file: it is looked for once
    struct Motors {
        WORD low, high;
    };
    using SetState = DWORD(WINAPI*)(DWORD, Motors*);
    static const SetState set_state = [] {
        HMODULE lib = LoadLibraryA("xinput1_4.dll");
        if (lib == nullptr) lib = LoadLibraryA("xinput9_1_0.dll");
        return lib != nullptr ? reinterpret_cast<SetState>(reinterpret_cast<void*>(GetProcAddress(lib, "XInputSetState"))) : nullptr;
    }();
    if (set_state == nullptr) return;
    Motors m{static_cast<WORD>(low * 48000.0f), static_cast<WORD>(high * 40000.0f)};
    set_state(static_cast<DWORD>(player_), &m);
#endif
}

}  // namespace drag
