#include "music_voice.h"

#include <algorithm>
#include <cmath>

namespace drag {

namespace {

constexpr float kRate = 44100.0f;
constexpr float kBeatsPerMinute = 96.0f;
constexpr int kStepSamples = static_cast<int>(kRate * 60.0f / kBeatsPerMinute / 4.0f);

float Hz(int midi) { return 440.0f * std::pow(2.0f, static_cast<float>(midi - 69) / 12.0f); }

// Four chords of a bar each: A minor, F, C and G
constexpr int kChords[4][3] = {{57, 60, 64}, {53, 57, 60}, {55, 60, 64}, {55, 59, 62}};
constexpr int kRoots[4] = {33, 29, 36, 31};
// Two phrases of two bars over the chords, as steps of the A minor scale from A4. -1 rests
constexpr int kScale[10] = {69, 71, 72, 74, 76, 79, 81, 83, 84, 88};
constexpr int kLead[2][32] = {
    {4, -1, -1, 2, -1, -1, 3, -1, 4, -1, -1, -1, 0, -1, -1, -1, 2, -1, -1, 0, -1, -1, 2, -1, 3, -1, 2, -1, 0, -1, -1, -1},
    {4, -1, -1, 5, -1, -1, 4, -1, 2, -1, -1, -1, 5, -1, -1, -1, 3, -1, -1, 3, -1, -1, 1, -1, 3, -1, 4, -1, 3, -1, 1, -1},
};
constexpr bool kBass[16] = {true, false, true, true, false, true, true, false, true, false, true, true, false, true, false, true};

float Saw(float phase) { return 2.0f * phase - 1.0f; }

void Turn(float& phase, float hz) {
    phase += hz / kRate;
    if (phase >= 1.0f) phase -= 1.0f;
}

}  // namespace

float MusicVoice::Noise() {
    seed_ ^= seed_ << 13;
    seed_ ^= seed_ >> 17;
    seed_ ^= seed_ << 5;
    return static_cast<float>(seed_ >> 8) / 8388608.0f - 1.0f;
}

void MusicVoice::NextStep() {
    ++step_;
    const int in_bar = step_ % 16;
    const int bar = step_ / 16;
    const int section = (bar / 8) % 4;      // eight bars each: chords, with the bass, everything, without the melody
    const bool bass = section >= 1;
    const bool lead = section == 0 || section == 2;
    const bool drums = section >= 1;
    if (in_bar == 0) {
        for (size_t i = 0; i < pad_hz_.size(); ++i) pad_hz_[i] = Hz(kChords[bar % 4][i]);
    }
    if (bass && kBass[in_bar]) {
        bass_hz_ = Hz(kRoots[bar % 4] + ((in_bar == 6 || in_bar == 13) ? 12 : 0));
        bass_env_ = in_bar % 4 == 0 ? 1.0f : 0.78f;
    }
    if (lead) {
        const int note = kLead[(bar / 2) % 2][step_ % 32];
        if (note >= 0) {
            lead_hz_ = Hz(kScale[note]);
            lead_env_ = 1.0f;
        }
    }
    if (drums) {
        if (in_bar == 0 || in_bar == 8 || (in_bar == 11 && bar % 2 == 1)) {
            kick_env_ = 1.0f;
            kick_phase_ = 0.0f;
        }
        if (in_bar == 4 || in_bar == 12) snare_env_ = 1.0f;
        if (in_bar % 4 == 2) hat_env_ = 1.0f;
        else if (in_bar % 2 == 1 && section == 2) hat_env_ = 0.35f;
    }
}

void MusicVoice::Render(float& left, float& right) {
    level_ += (target_ - level_) * (target_ > level_ ? 0.00004f : 0.00012f);
    if (target_ <= 0.0f && level_ < 0.0005f) {
        level_ = 0.0f;
        return;
    }
    if (left_in_step_ <= 0) {
        NextStep();
        left_in_step_ = kStepSamples;
    }
    --left_in_step_;

    // Drums. The kick pushes everything else down for a moment
    kick_env_ *= 0.99982f;
    Turn(kick_phase_, 44.0f + 110.0f * kick_env_ * kick_env_ * kick_env_ * kick_env_);
    const float kick = std::sin(kick_phase_ * 6.2831853f) * kick_env_ * kick_env_ * 0.42f;
    duck_ += ((1.0f - 0.45f * kick_env_) - duck_) * 0.004f;
    const float white = Noise();
    snare_env_ *= 0.99965f;
    snare_lp_ += (white - snare_lp_) * 0.38f;
    const float snare = snare_lp_ * snare_env_ * 0.30f;
    hat_env_ *= 0.9985f;
    hat_lp_ += (white - hat_lp_) * 0.55f;
    const float hat = (white - hat_lp_) * hat_env_ * 0.13f;

    // Chords: each note twice, slightly out of tune, one to each side, and a filter that breathes
    pad_level_ += (1.0f - pad_level_) * 0.00002f;
    pad_open_ += 0.06f / kRate;
    if (pad_open_ >= 1.0f) pad_open_ -= 1.0f;
    const float cut = 0.075f + 0.045f * std::sin(pad_open_ * 6.2831853f);
    float pl = 0.0f;
    float pr = 0.0f;
    for (size_t i = 0; i < 3; ++i) {
        Turn(pad_phase_[i * 2], pad_hz_[i] * 0.9975f);
        Turn(pad_phase_[i * 2 + 1], pad_hz_[i] * 1.0025f);
        pl += Saw(pad_phase_[i * 2]);
        pr += Saw(pad_phase_[i * 2 + 1]);
    }
    pad_lp_l_ += (pl - pad_lp_l_) * cut;
    pad_lp_r_ += (pr - pad_lp_r_) * cut;

    // Bass
    bass_env_ *= 0.99990f;
    Turn(bass_phase_, bass_hz_);
    const float open = 0.018f + 0.075f * bass_env_ * bass_env_;
    bass_lp_ += (Saw(bass_phase_) + (bass_phase_ < 0.5f ? 0.5f : -0.5f) - bass_lp_) * open;
    bass_lp2_ += (bass_lp_ - bass_lp2_) * std::min(1.0f, open * 2.0f);
    const float bass = bass_lp2_ * std::min(1.0f, bass_env_ * 1.6f) * 0.20f;

    // Melody: a soft pulse through the echo
    lead_env_ *= 0.99993f;
    Turn(lead_phase_, lead_hz_);
    const float tri = 4.0f * std::abs(lead_phase_ - 0.5f) - 1.0f;
    lead_lp_ += ((tri + (lead_phase_ < 0.25f ? 0.35f : -0.12f)) - lead_lp_) * 0.16f;
    const float lead = lead_lp_ * lead_env_ * lead_env_ * 0.12f;
    const float back = echo_[static_cast<size_t>(echo_at_)];
    echo_[static_cast<size_t>(echo_at_)] = lead + back * 0.42f;
    echo_at_ = (echo_at_ + 1) % kEcho;

    const float middle = (kick + snare + hat + bass * duck_) + lead;
    left += (middle + pad_lp_l_ * 0.115f * pad_level_ * duck_ + back * 0.55f) * level_;
    right += (middle + pad_lp_r_ * 0.115f * pad_level_ * duck_ + back * 0.30f) * level_;
}

}  // namespace drag
