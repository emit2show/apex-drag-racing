#pragma once

#include "../core/exhaust_pops.h"
#include "../core/start_sounds.h"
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
    float cut = 0.0f;            // 0..1, how hard a limiter is cutting right now, 0 = not on it
    int antilag = 0;             // 1 or 2 while the anti-lag burns fuel in the exhaust
    int bov_style = 0;           // 0 = classic psssh, 1 = turbo flutter (stututu), 2 = race whistle
    bool starter = false;        // the starter motor is pushing
    float burning = 1.0f;        // share of the cylinders that burn: less than all while it is catching, none when it is switched off
    int start_try = 0;           // changes each time the key is turned
    int start_recording = 0;
    float start_pitch = 1.0f;
    bool scripted_pops = false;  // the race says when the exhaust pops; otherwise the voice finds out by the throttle
    uint32_t pop_id = 0;         // number of the last run of pops, and what it takes to repeat it
    uint32_t pop_seed = 0;
    PopCause pop_cause = PopCause::LIFT;
    float pop_revs = 0.0f;
    float gear_whine = 0.0f;     // 0 = helical gears, 1 = a racing box with straight teeth
    float gear_ratio = 0.0f;     // of the gear that is in, 0 = none
    float final_drive = 0.0f;
    float wheel_hz = 0.0f;       // turns per second of the driven wheels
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
    void SetState(const EngineSoundState& s);
    void SetLevels(const SoundLevels& levels) { levels_ = levels; }
    void SetStarts(const StartSounds* starts) { starts_ = starts; }  // has to outlive the voice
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
    void Bang(float strength, bool dry = false);
    float RenderPops();
    float RenderGears();
    float RenderStarter();
    float StartSample(double at) const;
    void StepLimiter();

    EngineSoundState state_;
    SoundLevels levels_;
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
    // One explosion in the exhaust: a jump of pressure, the thump of the pipe and torn gas. No two have the same pitch
    struct Pop {
        float level = 0.0f, keep = 0.99f, low = 0.0f, cut = 0.2f;
        float thump = 0.0f, thump_keep = 0.998f, phase = 0.0f, step = 0.01f;
    };
    std::array<Pop, 6> pops_{};
    ExhaustPopRun pop_run_;
    uint32_t pop_seen_ = 0;
    bool pulling_ = false;
    // The limiter: the engine burns for a moment and is cut for another, over and over
    bool burning_ = true;
    int cut_left_ = 0;           // samples until it changes
    int shots_back_ = 0;         // combustions since the fuel came back
    float whine_ = 0.0f, whine_hz_ = 0.0f, whine_load_ = 0.0f, final_hz_ = 0.0f;
    float mesh_phase_ = 0.0f, final_phase_ = 0.0f, shaft_phase_ = 0.0f, tooth_ = 0.0f;
    float knock_ = 0.0f;         // Diesel: the fuel going off all at once, heard through the block
    // The recording of the start: where it is, and where it was, that fades away under it
    const StartSounds* starts_ = nullptr;
    enum class StartPart { NONE, TURNING, CAUGHT, DROPPED };
    StartPart start_part_ = StartPart::NONE;
    int start_seen_ = 0;
    double start_at_ = 0.0, start_old_ = 0.0;
    float start_mix_ = 1.0f, start_level_ = 0.0f, start_dull_ = 0.0f;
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
