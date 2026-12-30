#include "engine_voice.h"

#include <algorithm>
#include <cmath>

namespace drag {

namespace {

constexpr float kRate = 44100.0f;
constexpr float kSoundSpeed = 480.0f;  // m/s in hot exhaust gas
constexpr int kControlSamples = 32;
constexpr float kTwoPi = 6.2831853f;

// Pressure at the exhaust valve after it opens: a steep rise, a decay and a shallow suction wave
constexpr int kPulseTable = 1024;
constexpr float kPulseSpan = 16.0f;

const std::array<float, kPulseTable + 2>& PulseTable() {
    static const std::array<float, kPulseTable + 2> table = [] {
        std::array<float, kPulseTable + 2> t{};
        for (int i = 0; i < kPulseTable + 2; ++i) {
            const float u = static_cast<float>(i) * kPulseSpan / kPulseTable;
            const float back = u / 4.5f;
            t[static_cast<size_t>(i)] = u * std::exp(1.0f - u) - 0.26f * back * back * std::exp(2.0f * (1.0f - back));
        }
        return t;
    }();
    return table;
}

float OnePole(float hz) { return 1.0f - std::exp(-kTwoPi * std::clamp(hz, 5.0f, 16000.0f) / kRate); }

float SoftClip(float x) { return x / (1.0f + std::abs(x)); }

}  // namespace

void ResonantFilter::Tune(float hz, float q) {
    g_ = std::tan(3.1415927f * std::clamp(hz, 20.0f, 15000.0f) / kRate);
    k_ = 1.0f / std::max(0.3f, q);
    a1_ = 1.0f / (1.0f + g_ * (g_ + k_));
    a2_ = g_ * a1_;
    a3_ = g_ * a2_;
}

void ResonantFilter::Step(float in) {
    const float v3 = in - ic2_;
    band_ = a1_ * ic1_ + a2_ * v3;
    low_ = ic2_ + a2_ * ic1_ + a3_ * v3;
    ic1_ = 2.0f * band_ - ic1_;
    ic2_ = 2.0f * low_ - ic2_;
}

float EngineVoice::PulseAt(float u) const {
    if (u >= kPulseSpan) return 0.0f;
    const float f = u * (kPulseTable / kPulseSpan);
    const int i = static_cast<int>(f);
    const float t = f - static_cast<float>(i);
    const auto& table = PulseTable();
    return table[static_cast<size_t>(i)] * (1.0f - t) + table[static_cast<size_t>(i) + 1] * t;
}

void EngineVoice::Configure(const SoundProfile& p) {
    built_ = p;
    configured_ = true;

    // Firing points in degrees of the 720 degree cycle, and which exhaust bank each one feeds
    struct Shot { float deg; int bank; };
    std::vector<Shot> order;
    order.reserve(16);
    float bank_ms = 0.0f;
    float cyl_litres = p.displacement_l / static_cast<float>(std::max(1, p.cylinders));
    pulse_width_ = 0.021f;
    grit_ = 0.16f + p.rasp * 0.30f;
    auto even = [&](int n, bool two_banks) {
        for (int i = 0; i < n; ++i) order.push_back({720.0f * static_cast<float>(i) / static_cast<float>(n), two_banks ? i % 2 : 0});
    };
    switch (p.layout) {
        case EngineLayout::INLINE:
            even(p.cylinders, false);
            break;
        case EngineLayout::BOXER4:  // unequal headers: two pulses arrive late, hence the rumble
            order = {{0.0f, 0}, {180.0f, 0}, {360.0f, 1}, {540.0f, 1}};
            bank_ms = 3.4f;
            break;
        case EngineLayout::V8_CROSS:  // left-left / right-right pairs give the burble of a cross-plane V8
            order = {{0.0f, 0}, {90.0f, 1}, {180.0f, 1}, {270.0f, 0}, {360.0f, 1}, {450.0f, 0}, {540.0f, 0}, {630.0f, 1}};
            bank_ms = 2.7f;
            break;
        case EngineLayout::V10_ODD:  // shared crank pins on a 90 degree block: 90 and 54 degrees in turn
            for (int i = 0; i < 5; ++i) {
                order.push_back({144.0f * static_cast<float>(i), 0});
                order.push_back({144.0f * static_cast<float>(i) + 90.0f, 1});
            }
            bank_ms = 1.6f;
            break;
        case EngineLayout::ROTARY: {  // a rotor fires once per turn of the shaft, through a port that opens at once
            const int rotors = p.displacement_l > 1.85f ? 3 : 2;
            even(rotors * 2, false);
            cyl_litres = 0.65f;
            pulse_width_ = 0.012f;
            grit_ = 0.62f;
            break;
        }
        case EngineLayout::BANKED:
            even(p.cylinders, true);
            bank_ms = p.cylinders == 6 ? 1.3f : 0.6f;
            break;
    }

    // Small fixed differences between cylinders and pipes give each engine its own timbre
    SoundNoise dice(p.seed | 1u);
    for (int i = 0; i < 8; ++i) dice.Next();
    count_ = std::min(static_cast<int>(order.size()), 16);
    for (int i = 0; i < count_; ++i) {
        Cylinder& c = cylinders_[static_cast<size_t>(i)];
        c.angle = order[static_cast<size_t>(i)].deg / 720.0f;
        c.bank = order[static_cast<size_t>(i)].bank;
        c.gain = 1.0f + dice.Next() * (0.05f + p.unevenness * 0.30f);
        c.shot = 1.0f;
        c.fired = false;
    }
    const float size = std::clamp(std::cbrt(std::max(0.2f, cyl_litres) / 0.5f), 0.8f, 1.3f);
    pulse_width_ *= size;
    bank_delay_ = bank_ms * 0.001f * kRate;
    pipe_len_ = std::clamp(2.0f * (3.1f + dice.Next() * 0.5f) * size / kSoundSpeed * kRate, 64.0f, kDelaySize - 2.0f);
    header_len_ = std::clamp(2.0f * (0.72f + dice.Next() * 0.16f) * size / kSoundSpeed * kRate, 16.0f, kDelaySize - 2.0f);
    body_hz_ = (118.0f + dice.Next() * 14.0f) / (size * size);

    // Same loudness whatever the number of cylinders
    float mean = 0.0f;
    float power = 0.0f;
    constexpr int kProbe = 512;
    for (int i = 0; i < kProbe; ++i) {
        float v = 0.0f;
        for (int k = 0; k < count_; ++k) {
            float x = static_cast<float>(i) / kProbe - cylinders_[static_cast<size_t>(k)].angle;
            if (x < 0.0f) x += 1.0f;
            v += PulseAt(x / (pulse_width_ * 1.8f)) * cylinders_[static_cast<size_t>(k)].gain;
        }
        mean += v;
        power += v * v;
    }
    mean /= kProbe;
    level_ = 1.0f / std::sqrt(std::max(0.002f, power / kProbe - mean * mean));
}

void EngineVoice::ControlTick() {
    const EngineSoundState& s = state_;
    const SoundProfile& p = s.profile;
    if (!configured_ || p.seed != built_.seed || p.layout != built_.layout) Configure(p);

    const float cycles = std::max(1.0f, rpm_ / 120.0f);
    // The hot cam opens the valves more and for longer: shorter, sharper pulses and an intake that roars
    const float bright = s.two_cams ? 0.84f + 0.62f * cam_ : 1.0f;
    inv_width_ = 1.0f / (pulse_width_ * 0.62f * (s.two_cams ? 1.06f - 0.30f * cam_ : 1.0f) + 0.00026f * cycles);

    // Factory silencer: only the low end gets through. A straight pipe lets the edge of each pulse out.
    const float open = std::clamp(s.exhaust_open, 0.0f, 1.0f);
    const float turbine = s.diesel ? 0.56f : s.turbo ? 0.72f : 1.0f;  // the turbine chops the pulses
    const float rev = std::clamp(rpm_ / std::max(3000.0f, s.redline_rpm), 0.0f, 1.1f);
    const float closed_hz = 420.0f + 760.0f * throttle_ + 640.0f * rev;
    const float open_hz = 1300.0f + 3600.0f * throttle_ + 2200.0f * rev;
    muffler_a_ = OnePole((closed_hz + (open_hz - closed_hz) * std::pow(open, 0.8f)) * turbine * bright * (0.85f + 0.5f * p.rasp));
    // Wider, freer pipes resonate lower: the note gets deeper as well as louder
    body_.Tune(body_hz_ * (1.0f - 0.34f * open), 1.3f + open * 1.1f);
    intake_.Tune((330.0f + 260.0f * rev) * (1.0f + 0.45f * cam_), 1.8f + 0.9f * cam_);
    if (s.diesel) {
        const float bulk = std::clamp(std::cbrt(p.displacement_l / static_cast<float>(std::max(1, p.cylinders)) / 0.5f), 0.8f, 1.35f);
        block_.Tune(1350.0f / bulk, 2.4f);
        ring_.Tune(3000.0f / bulk, 3.4f);
    }
    whistle_.Tune(2600.0f + 5200.0f * std::sqrt(std::clamp(boost_ / 2.2f, 0.0f, 1.0f)) + 700.0f * rev, 26.0f);
}

void EngineVoice::SetState(const EngineSoundState& s) {
    state_ = s;
    if (s.scripted_pops && s.pop_id != pop_seen_) {
        if (s.pop_id != 0) pop_run_.Start(s.pop_seed, s.pop_cause, s.crackle, s.pop_revs);
        pop_seen_ = s.pop_id;
    }
}

void EngineVoice::Bang(float strength, bool dry) {
    Pop* quiet = &pops_[0];
    for (Pop& p : pops_) {
        if (p.level < quiet->level) quiet = &p;
    }
    Pop& p = *quiet;
    // Small ones are dry cracks at the tip; the big ones fill the whole pipe and boom
    const float dice = noise_.Next() * 0.5f + 0.5f;
    const float size = dry ? 0.10f + 0.10f * dice : std::clamp(strength * (0.45f + 0.75f * dice), 0.0f, 1.4f);
    p.level = strength;
    p.keep = std::exp(-1.0f / (kRate * (0.0035f + 0.0150f * size)));
    p.cut = OnePole(5200.0f * std::exp(-1.35f * size) * (0.75f + 0.5f * (noise_.Next() * 0.5f + 0.5f)));
    p.thump = strength * (0.55f + 0.65f * size);
    p.thump_keep = std::exp(-1.0f / (kRate * (0.010f + 0.022f * size)));
    p.phase = 0.0f;
    p.step = (190.0f - 85.0f * size + 26.0f * noise_.Next()) / kRate;
}

float EngineVoice::RenderPops() {
    float out = 0.0f;
    for (Pop& p : pops_) {
        if (p.level < 0.004f && p.thump < 0.004f) continue;
        const float white = noise_.Next();
        p.low += (white * 1.9f - p.low) * p.cut;
        p.phase += p.step;
        p.step *= 0.99994f;
        out += std::tanh(p.low * 2.6f) * p.level + std::sin(p.phase * kTwoPi) * p.thump;
        p.level *= p.keep;
        p.thump *= p.thump_keep;
    }
    return out;
}

// On the limiter. The Diesels follow recordings of real ones with a hard cut: some 21 cuts a second whatever the injection,
// but a distributor pump burns for most of each one, evenly, and pumps in the injectors give short, dry and ragged bursts
void EngineVoice::StepLimiter() {
    const EngineSoundState& s = state_;
    if (s.cut <= 0.0f) {
        burning_ = true;
        cut_left_ = 0;
        shots_back_ = 100;
        return;
    }
    if (--cut_left_ > 0) return;
    burning_ = !burning_;
    float ms = burning_ ? 26.0f : 34.0f;
    float wobble = 0.30f;
    if (s.diesel) {
        switch (s.profile.injection) {
            case Injection::PUMP: ms = burning_ ? 25.5f : 22.0f; wobble = 0.12f; break;
            case Injection::UNIT: ms = burning_ ? 18.5f : 28.0f; wobble = 0.28f; break;
            case Injection::RAIL: ms = burning_ ? 21.0f : 25.0f; wobble = 0.16f; break;
        }
    }
    cut_left_ = static_cast<int>(ms * (1.0f + wobble * noise_.Next()) * 0.001f * kRate);
    if (!burning_) return;
    shots_back_ = 0;
    if (s.diesel) return;
    // Petrol that went through unburnt meets the first flame that comes out: sometimes it goes off, sometimes it does not
    const float dice = noise_.Next() * 0.5f + 0.5f;
    if (dice < (0.06f + 0.80f * s.crackle) * s.cut) {
        const float r = noise_.Next() * 0.5f + 0.5f;
        Bang((0.22f + 0.40f * s.crackle) * (0.55f + 1.35f * r * r));
    }
}

// Straight teeth meet all at once along their whole width, and each meeting is heard. One pair is the gear that is in, so
// its note jumps at every change; the other is the final drive, that only follows the speed of the car
float EngineVoice::RenderGears() {
    const EngineSoundState& s = state_;
    const bool meshed = s.gear_whine > 0.01f && s.gear_ratio > 0.1f && s.final_drive > 0.1f;
    if (!meshed && whine_ < 0.0005f) return 0.0f;
    const float want = meshed ? s.gear_whine : 0.0f;
    whine_ += (want - whine_) * (want > whine_ ? 0.0010f : 0.0030f);
    whine_load_ += ((0.38f + 0.62f * s.throttle) - whine_load_) * 0.0012f;
    const float out_hz = s.wheel_hz * s.final_drive;             // shaft that leaves the gearbox
    const float in_hz = out_hz * s.gear_ratio;                   // and the one that comes from the clutch
    const float teeth = std::round(42.0f / (1.0f + std::max(0.4f, s.gear_ratio)));
    const float pinion = std::round(56.0f / (1.0f + std::max(1.5f, s.final_drive)));
    if (meshed) {
        whine_hz_ += (in_hz * teeth - whine_hz_) * 0.0040f;
        final_hz_ += (out_hz * pinion - final_hz_) * 0.0040f;
    }
    mesh_phase_ += whine_hz_ / kRate;
    mesh_phase_ -= std::floor(mesh_phase_);
    final_phase_ += final_hz_ / kRate;
    final_phase_ -= std::floor(final_phase_);
    shaft_phase_ += in_hz / kRate;
    shaft_phase_ -= std::floor(shaft_phase_);
    tooth_ += (noise_.Next() - tooth_) * 0.02f;
    auto tone = [](float phase, float hz) {
        const float a = phase * kTwoPi;
        const float air = std::clamp(1.0f - hz / 7000.0f, 0.0f, 1.0f);
        return std::sin(a) + 0.42f * air * std::sin(2.0f * a + 0.7f) + 0.20f * air * air * std::sin(3.0f * a + 1.9f);
    };
    // Shafts are never quite centred, and no tooth is exactly like the next
    const float beat = 1.0f + 0.22f * std::sin(shaft_phase_ * kTwoPi) + 1.6f * tooth_;
    const float heard_a = std::clamp((whine_hz_ - 160.0f) / 900.0f, 0.0f, 1.0f);
    const float heard_b = std::clamp((final_hz_ - 160.0f) / 900.0f, 0.0f, 1.0f);
    return (tone(mesh_phase_, whine_hz_) * beat * heard_a + 0.60f * tone(final_phase_, final_hz_) * heard_b) * whine_ * whine_load_ * 0.135f;
}

float EngineVoice::StartSample(double at) const {
    const std::vector<float>& x = starts_->samples;
    const size_t i = static_cast<size_t>(std::max(0.0, at));
    if (i + 1 >= x.size()) return 0.0f;
    const float t = static_cast<float>(at - static_cast<double>(i));
    return x[i] * (1.0f - t) + x[i + 1] * t;
}

// A real starter on a real engine. It goes round the same turn for as long as this engine needs, and from the moment it
// catches the recording goes on to its end while the engine of the car takes over
float EngineVoice::RenderStarter() {
    const EngineSoundState& s = state_;
    if (starts_ == nullptr || starts_->list.empty()) return 0.0f;
    const StartRecording& r = starts_->list[static_cast<size_t>(std::clamp(s.start_recording, 0, static_cast<int>(starts_->list.size()) - 1))];
    const float step = starts_->rate / kRate * s.start_pitch;
    const auto jump = [this](double to) {
        start_old_ = start_at_;
        start_at_ = to;
        start_mix_ = 0.0f;
    };
    if (s.starter && s.start_try != start_seen_) {
        start_seen_ = s.start_try;
        start_part_ = StartPart::TURNING;
        start_at_ = r.from;
        start_mix_ = start_level_ = 1.0f;
    }
    if (start_part_ == StartPart::NONE) return 0.0f;
    if (start_part_ == StartPart::TURNING && !s.starter) {
        start_part_ = s.burning > 0.0f ? StartPart::CAUGHT : StartPart::DROPPED;
        if (start_part_ == StartPart::CAUGHT) jump(r.caught);
    }
    if (start_part_ == StartPart::TURNING && start_at_ >= r.loop_to) jump(start_at_ - (r.loop_to - r.loop_from));
    if (start_part_ == StartPart::DROPPED) start_level_ *= 0.9994f;
    if (start_at_ >= r.to || start_level_ < 0.002f) {
        start_part_ = StartPart::NONE;
        return 0.0f;
    }
    float out = StartSample(start_at_);
    if (start_mix_ < 1.0f) {
        out = out * std::sqrt(start_mix_) + StartSample(start_old_) * std::sqrt(1.0f - start_mix_);
        start_mix_ += 1.0f / (0.030f * kRate);
        start_old_ += step;
    }
    start_at_ += step;
    // Towards its end it gets duller, until only the engine of the car is heard
    const float left = start_part_ == StartPart::CAUGHT ? std::clamp(static_cast<float>(r.to - start_at_) / static_cast<float>(std::max(1, r.to - r.caught)), 0.0f, 1.0f) : 1.0f;
    start_dull_ += (out - start_dull_) * (0.10f + 0.90f * left * left);
    return start_dull_ * start_level_;
}

void EngineVoice::Render(float& left, float& right) {
    const EngineSoundState& s = state_;
    fade_ += ((s.active ? 1.0f : 0.0f) - fade_) * 0.0012f;
    if (!s.active && fade_ < 0.0005f) return;
    rpm_ += (s.rpm - rpm_) * 0.0040f;
    throttle_ += (s.throttle - throttle_) * 0.0035f;
    boost_ += (s.boost_bar - boost_) * 0.0008f;
    cam_ += ((s.hot_cam ? 1.0f : 0.0f) - cam_) * 0.0014f;  // some 15 ms: the change is heard as a step
    if (tick_-- <= 0) {
        tick_ = kControlSamples - 1;
        ControlTick();
    }

    const float open = s.exhaust_open;
    const float white = noise_.Next();
    const float rev = std::clamp(rpm_ / std::max(3000.0f, s.redline_rpm), 0.0f, 1.1f);
    const float idle_part = std::clamp(1.0f - (rpm_ - s.idle_rpm) / (s.idle_rpm * 1.6f), 0.0f, 1.0f) * (1.0f - throttle_);

    // Going slowly it is held back by each compression and jumps past it: by the starter, and in the last turns before it stops
    const float squeeze = 0.5f + 0.5f * std::cos(static_cast<float>(cycle_) * static_cast<float>(count_) * kTwoPi);
    const float slow = std::clamp((620.0f - rpm_) / 330.0f, 0.0f, 1.0f);
    const float drag = 1.0f + slow * (s.diesel ? 0.42f : 0.30f) * (1.0f - 2.0f * squeeze);
    cycle_ += static_cast<double>(rpm_ * drag) / 120.0 / static_cast<double>(kRate);
    if (cycle_ >= 1.0) cycle_ -= 1.0;
    const float at = static_cast<float>(cycle_);

    StepLimiter();
    float bank[2] = {0.0f, 0.0f};
    for (int k = 0; k < count_; ++k) {
        Cylinder& c = cylinders_[static_cast<size_t>(k)];
        float x = at - c.angle;
        if (x < 0.0f) x += 1.0f;
        if (x < 0.5f) {
            if (!c.fired) {
                // A new combustion: never exactly like the last one, and quite irregular at idle with a big camshaft
                c.fired = true;
                const float spread = 0.05f + idle_part * (0.10f + 0.55f * s.cam_lope);
                c.shot = 1.0f + noise_.Next() * spread;
                const float dice = noise_.Next() * 0.5f + 0.5f;
                if (s.burning < 1.0f && noise_.Next() * 0.5f + 0.5f >= s.burning) {
                    c.shot *= s.starter ? 0.10f : 0.34f;  // only air going in and out, and the recording already has it
                } else if (s.burning < 1.0f && !s.diesel) {
                    c.shot *= 1.25f + 0.55f * noise_.Next();  // catching: rich and uneven
                } else if (s.diesel) {
                    // The fuel waits a moment and burns with a knock, worst when cold, slow and without boost
                    float knock = (0.62f + 0.30f * throttle_) * std::clamp(1.05f - 0.72f * rev - 0.16f * boost_, 0.16f, 1.0f);
                    if (s.cut > 0.0f) {
                        const Injection from = s.profile.injection;
                        if (!burning_) {
                            // No fuel at all: what is left is the engine pumping air
                            c.shot *= from == Injection::PUMP ? 0.03f : 0.55f;
                            knock = 0.0f;
                        } else {
                            // Cooler cylinders and a full charge: the first ones back go off like shots
                            const float first = shots_back_ == 0 ? 1.0f : shots_back_ == 1 ? 0.62f : 0.18f;
                            c.shot *= from == Injection::PUMP ? 0.95f + 0.25f * first : 0.85f + 1.05f * first;
                            knock = from == Injection::PUMP ? 1.55f + 0.70f * first : 0.55f + 2.10f * first;
                            if (from != Injection::PUMP && shots_back_ < 2) Bang((0.34f + 0.42f * open) * first * (0.6f + 0.8f * dice), true);
                        }
                        ++shots_back_;
                    }
                    knock_ = std::max(knock_, knock * (0.62f + 0.38f * dice) * c.gain);
                } else if (s.cut > 0.0f && !burning_) {
                    c.shot *= 1.0f - 0.92f * s.cut;
                } else if (s.antilag > 0 && dice < (s.antilag == 2 ? 0.16f : 0.06f)) {
                    Bang((s.antilag == 2 ? 0.55f : 0.35f) * (0.35f + 0.9f * (noise_.Next() * 0.5f + 0.5f)));
                }
            }
        } else {
            c.fired = false;
        }
        bank[c.bank] += PulseAt(x * inv_width_) * c.gain * c.shot;
    }

    pos_ = (pos_ + 1) & (kDelaySize - 1);
    auto tap = [&](const std::array<float, kDelaySize>& buf, float len) {
        const int i = static_cast<int>(len);
        const float t = len - static_cast<float>(i);
        return buf[static_cast<size_t>((pos_ - i) & (kDelaySize - 1))] * (1.0f - t) + buf[static_cast<size_t>((pos_ - i - 1) & (kDelaySize - 1))] * t;
    };
    bank_buf_[static_cast<size_t>(pos_)] = bank[1];
    float gas = (bank[0] + (bank_delay_ > 1.0f ? tap(bank_buf_, bank_delay_) * 0.86f : bank[1])) * level_;
    dc_ += (gas - dc_) * 0.0022f;
    gas -= dc_;

    // Hot gas is noisy exactly while a pulse is passing
    hiss_ += (white - hiss_) * 0.55f;
    gas *= 0.30f + 0.70f * std::max(throttle_, 0.55f * slow) + 0.10f * idle_part;
    if (throttle_ > 0.55f) pulling_ = true;
    if (pulling_ && throttle_ < 0.22f) {
        pulling_ = false;
        if (!s.scripted_pops && !s.diesel && rev > 0.40f) pop_run_.Start(static_cast<uint32_t>(noise_.Next() * 2.0e9f + 2.1e9f), PopCause::LIFT, s.crackle, rev);
    }
    if (s.throttle > 0.45f && s.pop_cause == PopCause::LIFT) pop_run_.Stop();
    if (const float pop = pop_run_.Step(1.0f / kRate); pop > 0.0f) Bang(pop);
    // Bangs start inside the pipe, so they ring like it does, and burst out of its end at the same time
    const float bangs = RenderPops();
    gas += bangs * 0.55f * levels_.pops;
    gas += (white - hiss_) * std::max(0.0f, gas) * grit_ * (0.5f + 0.9f * rev);

    // Standing waves in the header and in the full length of the pipe
    header_lp_ += (tap(header_buf_, header_len_) - header_lp_) * 0.62f;
    const float header = gas - header_lp_ * 0.52f;
    header_buf_[static_cast<size_t>(pos_)] = header;
    pipe_lp_ += (tap(pipe_buf_, pipe_len_) - pipe_lp_) * 0.22f;
    const float pipe = header - pipe_lp_ * 0.46f;
    pipe_buf_[static_cast<size_t>(pos_)] = pipe;

    muff1_ += (pipe - muff1_) * muffler_a_;
    muff2_ += (muff1_ - muff2_) * muffler_a_;
    body_.Step(pipe);
    float exhaust = muff2_ * (0.46f + 0.26f * open) + body_.Band() * (0.26f + 0.42f * open) + pipe * (0.030f + 0.110f * open);

    // An open pipe end radiates the changes in flow, not the flow itself: the overtones carry further than the note
    tip_lp_ += (exhaust - tip_lp_) * 0.075f;
    exhaust = exhaust * 0.30f + (exhaust - tip_lp_) * 1.45f + body_.Band() * (0.06f + 0.50f * open);
    exhaust = std::tanh(exhaust * (0.42f - 0.08f * open)) * (0.92f + 0.10f * open);

    intake_.Step(gas);
    const float breath = s.diesel ? std::max(0.40f, throttle_) : throttle_;
    float front = intake_.Band() * breath * (0.10f + 0.34f * s.intake_open + 0.26f * cam_) * (0.4f + 0.6f * rev);
    front += (white - hiss_) * (0.004f + 0.014f * rev + 0.016f * idle_part * (0.6f + 0.8f * std::abs(gas)));  // valve gear and belts

    if (s.diesel) {
        const float hit = white * knock_;
        knock_ *= 0.9885f;
        block_.Step(hit);
        ring_.Step(hit);
        front += block_.Band() * 3.1f + ring_.Band() * 1.5f;
        exhaust += block_.Band() * 0.7f;
    }

    float air = 0.0f;
    if (s.supercharger && boost_ > 0.03f) {
        // Rotor lobes meshing: a whine locked to the engine speed
        blower_phase_ += rpm_ / 60.0f * 9.6f / kRate;
        blower_phase_ -= std::floor(blower_phase_);
        const float w = std::sin(blower_phase_ * kTwoPi) + 0.45f * std::sin(blower_phase_ * 2.0f * kTwoPi) + 0.22f * std::sin(blower_phase_ * 3.0f * kTwoPi);
        air += w * std::clamp(boost_ / 1.2f, 0.0f, 1.0f) * (0.035f + 0.055f * s.whistle_gain) * (0.35f + 0.65f * throttle_);
    } else if (boost_ > 0.03f) {
        whistle_.Step(white);
        turbo_phase_ += (2600.0f + 5200.0f * std::sqrt(std::clamp(boost_ / 2.2f, 0.0f, 1.0f)) + 700.0f * rev) / kRate;
        turbo_phase_ -= std::floor(turbo_phase_);
        const float diesel_whistle = s.diesel ? 1.38f : 1.0f;
        air += (whistle_.Band() * 1.5f + std::sin(turbo_phase_ * kTwoPi) * (s.diesel ? 0.16f : 0.10f)) * std::clamp(boost_ / 1.8f, 0.0f, 1.0f) * s.whistle_gain * 0.16f * diesel_whistle;
    }

    const float starter = RenderStarter();

    const float drive = fade_ * (s.two_cams ? 0.90f + 0.26f * cam_ : 1.0f);
    // Each part of the car has its own level
    const float shot = bangs * (0.40f + 0.75f * open) * levels_.pops;
    const float teeth = RenderGears() * (levels_.gear_whine ? levels_.gears : 0.0f);
    exhaust = exhaust * levels_.engine + shot;
    front = front * levels_.engine + air * levels_.turbo + teeth;
    const float start = starter * levels_.engine;
    left += (exhaust * 1.00f + front * 0.70f + start) * drive;
    right += (exhaust * 0.82f + front * 1.00f + start) * drive;
}

float TireVoice::Render() {
    const float want = std::clamp((slip_ - 0.03f) * 1.5f, 0.0f, 1.0f);
    level_ += (want - level_) * (want > level_ ? 0.0010f : 0.00028f);
    if (level_ < 0.0008f && want <= 0.0f) return 0.0f;
    speed_ += (slide_ - speed_) * 0.0006f;
    const float white = noise_.Next();
    const float fast = std::clamp(speed_ / 26.0f, 0.0f, 1.0f);

    if (tick_-- <= 0) {
        tick_ = kControlSamples - 1;
        chatter_ += (noise_.Next() * 2.6f - chatter_) * 0.13f;
        for (Wheel& w : wheels_) {
            // The pitch wanders with the load on the tread and shivers as it grips and lets go
            w.drift += (noise_.Next() * 9.0f - w.drift) * 0.012f;
            w.jitter += (noise_.Next() * 2.4f - w.jitter) * 0.22f;
            w.hz = w.tone * (1.0f - 0.24f * fast) * (1.0f + 0.055f * w.drift + 0.012f * w.jitter);
            w.low.Tune(w.hz, 9.0f);
            w.mid.Tune(w.hz * 2.0f, 8.0f);
            w.high.Tune(w.hz * 3.0f, 7.0f);
        }
        scrub_.Tune(1050.0f + 500.0f * fast + 110.0f * chatter_, 0.8f);
        roar_.Tune(190.0f + 70.0f * fast, 0.9f);
        air_a_ = OnePole(1500.0f + 900.0f * fast);
    }

    float howl = 0.0f;
    for (Wheel& w : wheels_) {
        // Tread blocks stick and let go once per cycle, each time with a different force
        w.phase += w.hz / kRate;
        if (w.phase >= 1.0f) {
            w.phase -= 1.0f;
            w.force = 0.72f + 0.42f * noise_.Next();
        }
        const float stick = (w.phase * 2.0f - 1.0f) * w.force + white * 0.55f;
        w.low.Step(stick);
        w.mid.Step(stick);
        w.high.Step(stick);
        howl += w.low.Band() + w.mid.Band() * 0.75f + w.high.Band() * 0.42f;
    }
    scrub_.Step(white);
    roar_.Step(white);
    air_ += (scrub_.Band() - air_) * air_a_;

    const float shake = std::clamp(0.74f + 0.40f * chatter_, 0.18f, 1.35f);
    howl = SoftClip(howl * 2.6f) * shake * (1.0f - 0.45f * fast);
    const float rough = air_ * (0.16f + 0.40f * fast) + roar_.Band() * (0.40f + 0.80f * fast);
    return (howl * 1.15f + rough * 1.2f) * level_;
}

}  // namespace drag
