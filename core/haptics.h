#pragma once

namespace drag {

// What the hands feel: the controllers of the Switch and the motor of the phone. Nothing on the PC
class Haptics {
public:
    static Haptics& Instance();

    void SetEnabled(bool on);
    // One knock, 0..1 strong. A stronger one replaces a weaker one that is still running
    void Pulse(float strength, float seconds);
    // Steady shake for as long as it is asked for on every frame
    void Rumble(float strength);
    // Once per frame, at its end
    void Update(float dt);

private:
    Haptics() = default;
    void Send(float low, float high);

    bool enabled_ = true;
    float pulse_ = 0.0f;
    float pulse_left_ = 0.0f;
    float pulse_sec_ = 0.01f;
    float rumble_ = 0.0f;
    float sent_low_ = 0.0f;
    float sent_high_ = 0.0f;
#if defined(__SWITCH__) || defined(__ANDROID__)
    float wait_ = 0.0f;
#endif
#ifdef __SWITCH__
    bool ready_ = false;
#endif
};

}  // namespace drag
