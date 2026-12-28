#pragma once

namespace drag {

// What the hands feel: the controllers of the Switch and the motor of the phone. Nothing on the PC
class Haptics {
public:
    static Haptics& Instance() { return Of(0); }
    static Haptics& Of(int player);   // 1 = the second one, in the races for two
    // Whose hands: number and style of the controller as the console knows them, or below 0 for whoever is playing alone
    void SetMotors(int controller, int style);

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

    int player_ = 0;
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
    int controller_ = -1;
    int style_ = 0;
#endif
};

}  // namespace drag
