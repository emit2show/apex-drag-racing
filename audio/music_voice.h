#pragma once

#include <array>
#include <cstdint>

namespace drag {

// The music of the menus, played note by note: bass, chords, a melody with an echo and quiet drums. No files
class MusicVoice {
public:
    void SetLevel(float level) { target_ = level; }  // 0 stops it, slowly
    // Adds one sample to both channels
    void Render(float& left, float& right);

private:
    void NextStep();
    float Noise();

    static constexpr int kEcho = 21600;

    float target_ = 0.0f;
    float level_ = 0.0f;
    int step_ = -1;                 // sixteenths since the song started
    int left_in_step_ = 0;

    std::array<float, 6> pad_phase_{0.1f, 0.4f, 0.7f, 0.2f, 0.9f, 0.5f};
    std::array<float, 3> pad_hz_{220.0f, 261.6f, 329.6f};
    float pad_lp_l_ = 0.0f, pad_lp_r_ = 0.0f, pad_level_ = 0.0f, pad_open_ = 0.0f;
    float bass_phase_ = 0.0f, bass_hz_ = 55.0f, bass_env_ = 0.0f, bass_lp_ = 0.0f, bass_lp2_ = 0.0f, bass_level_ = 0.0f;
    float lead_phase_ = 0.0f, lead_hz_ = 440.0f, lead_env_ = 0.0f, lead_lp_ = 0.0f;
    float kick_env_ = 0.0f, kick_phase_ = 0.0f, snare_env_ = 0.0f, snare_lp_ = 0.0f, hat_env_ = 0.0f, hat_lp_ = 0.0f, duck_ = 1.0f;
    std::array<float, kEcho> echo_{};
    int echo_at_ = 0;
    uint32_t seed_ = 0x51F15EEDu;
};

}  // namespace drag
