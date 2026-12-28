#include "haptics.h"

#ifdef __SWITCH__
#include <switch.h>
#endif
#ifdef __ANDROID__
#include "jni_scope.h"
#endif

#include <algorithm>
#include <cmath>
#include <iterator>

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

void Haptics::Update(float dt) {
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

void Haptics::Send(float low, float high) {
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
        const HidVibrationValue v{low * 0.65f, 130.0f, high * 0.40f, 240.0f};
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
    v.freq_low = 130.0f;
    v.amp_high = high * 0.40f;
    v.freq_high = 240.0f;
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
}

}  // namespace drag
