#pragma once

#include "../core/types.h"
#include <array>
#include <cstdint>
#include <vector>

namespace drag {

struct EngineSoundState {
    bool active = false;
    float rpm = 900.0f;
    float idle_rpm = 850.0f;
    float redline_rpm = 7000.0f;
    float throttle = 0.0f;
    float boost_bar = 0.0f;
    float whistle_gain = 0.35f;
    float exhaust_open = 0.0f;   // 0 = factory silencer, 1 = straight pipe
    float intake_open = 0.0f;    // 0 = factory airbox, 1 = open throttle bodies
    float crackle = 0.0f;        // 0 = clean factory map, 1 = race map with an open exhaust
    float cam_lope = 0.0f;       // 0 = factory camshaft, 1 = drag camshaft
    bool two_cams = false;       // mild and hot cam profiles (VTEC)
    bool hot_cam = false;        // the hot one is in
    bool turbo = false;
    bool supercharger = false;
    bool ignition_cut = false;   // rev limiter
    bool diesel = false;
    SoundProfile profile;
};

// Two-pole resonant filter (topology-preserving), cheap to retune while running
class ResonantFilter {
public:
    void Tune(float hz, float q);
    void Step(float in);
    float Low() const { return low_; }
    float Band() const { return band_ * k_; }  // unity gain at the centre frequency

private:
    float g_ = 0.1f, k_ = 1.0f, a1_ = 1.0f, a2_ = 0.1f, a3_ = 0.01f;
    float ic1_ = 0.0f, ic2_ = 0.0f, low_ = 0.0f, band_ = 0.0f;
};

class SoundNoise {
public:
    explicit SoundNoise(uint32_t seed = 0x13579BDFu) : state_(seed) {}
    float Next() {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        return static_cast<float>(static_cast<int32_t>(state_)) * 4.6566129e-10f;
    }

private:
    uint32_t state_;
};

// One engine, built the way a real one makes its noise: every cylinder releases a pressure pulse at its own point of
// the firing order, the pulses of each bank travel down their own pipe, and the silencer decides how much gets out.
class EngineVoice {
public:
    explicit EngineVoice(uint32_t seed) : noise_(seed) {}
    void SetState(const EngineSoundState& s) { state_ = s; }
    // Adds this engine to one stereo sample: the exhaust leaves on the left (rear of the car), intake and turbo on the right
    void Render(float& left, float& right);

private:
    static constexpr int kDelaySize = 2048;
    struct Cylinder {
        float angle = 0.0f;   // firing point, 0..1 of a full cycle (720 degrees)
        int bank = 0;
        float gain = 1.0f;
        float shot = 1.0f;    // strength of the current combustion
        bool fired = false;
    };

    void Configure(const SoundProfile& p);
    void ControlTick();
    float PulseAt(float u) const;

    EngineSoundState state_;
    SoundNoise noise_;
    SoundProfile built_{};
    bool configured_ = false;

    std::array<Cylinder, 16> cylinders_{};
    int count_ = 4;
    float level_ = 1.0f;
    float pulse_width_ = 0.022f;
    float bank_delay_ = 0.0f;
    float pipe_len_ = 440.0f;
    float header_len_ = 100.0f;
    float body_hz_ = 130.0f;
    float grit_ = 0.2f;

    double cycle_ = 0.0;
    float rpm_ = 0.0f;
    float throttle_ = 0.0f;
    float boost_ = 0.0f;
    float fade_ = 0.0f;
    float cam_ = 0.0f;           // 0 mild, 1 hot
    int tick_ = 0;
    float inv_width_ = 20.0f;
    float muffler_a_ = 0.1f;
    float pop_ = 0.0f;
    float pop_low_ = 0.0f;
    float pop_keep_ = 0.9975f;
    float overrun_ = 0.0f;       // seconds of pops left after lifting off
    bool pulling_ = false;
    float knock_ = 0.0f;         // Diesel: the fuel going off all at once, heard through the block
    float turbo_phase_ = 0.0f;
    float blower_phase_ = 0.0f;

    std::array<float, kDelaySize> bank_buf_{};
    std::array<float, kDelaySize> pipe_buf_{};
    std::array<float, kDelaySize> header_buf_{};
    int pos_ = 0;
    float dc_ = 0.0f, pipe_lp_ = 0.0f, header_lp_ = 0.0f, muff1_ = 0.0f, muff2_ = 0.0f, hiss_ = 0.0f, tip_lp_ = 0.0f;
    ResonantFilter body_;
    ResonantFilter intake_;
    ResonantFilter whistle_;
    ResonantFilter block_;
    ResonantFilter ring_;
};

// Rubber sliding on asphalt: a howl of a few unstable narrow bands while the tread sticks and slips, drowned by a rough
// scrubbing roar as the slide gets faster
class TireVoice {
public:
    void Set(float slip, float slide_mps) {
        slip_ = slip;
        slide_ = slide_mps;
    }
    float Render();

private:
    SoundNoise noise_{0x5EED1234u};
    float slip_ = 0.0f, slide_ = 0.0f;
    float level_ = 0.0f, speed_ = 0.0f;
    float chatter_ = 0.0f, air_ = 0.0f, air_a_ = 0.3f;
    int tick_ = 0;
    struct Wheel {
        explicit Wheel(float t) : tone(t) {}
        float tone;  // natural pitch of this tyre
        float hz = 800.0f, phase = 0.0f, force = 1.0f, drift = 0.0f, jitter = 0.0f;
        ResonantFilter low, mid, high;
    };
    std::array<Wheel, 2> wheels_{Wheel{910.0f}, Wheel{1015.0f}};  // the two driven wheels beat against each other
    ResonantFilter scrub_;
    ResonantFilter roar_;
};

}  // namespace drag
