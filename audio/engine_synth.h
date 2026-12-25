#pragma once

#include "../core/types.h"
#include <raylib.h>
#include <cstdint>
#include <vector>

namespace drag {

struct SynthControlParams {
    bool active = true;
    float rpm = 900.0f;
    float redline_rpm = 7000.0f;
    float throttle = 0.0f;
    float boost_bar = 0.0f;
    float whistle_gain = 0.35f;
    float exhaust_bass = 0.2f;
    float tire_slip = 0.0f;
    bool nitro_active = false;
    bool rev_limiter_cut = false;
    SoundProfile profile;
};

class EngineAudioSynth {
public:
    static constexpr int kSampleRate = 44100;
    static constexpr int kChunkSamples = 1024;

    bool Initialize();
    void Shutdown();

    void SetParams(const SynthControlParams& params);
    void TriggerBackfire(float strength = 1.0f);
    void TriggerBOV(float strength = 1.0f);
    void TriggerEngineExplosion();
    void TriggerUiClick();

    void UpdateStream();
    void SetMasterVolume(float vol) { master_volume_ = vol; }

private:
    float NextNoise();
    void SynthesizeSamples(int16_t* stereo_out, int num_frames);

    bool initialized_ = false;
#ifdef __SWITCH__
    uint32_t sdl_audio_dev_ = 0;
#else
    AudioStream stream_{};
#endif
    std::vector<int16_t> pcm_buffer_;

    SynthControlParams params_{};
    float master_volume_ = 0.65f;

    // Oscillator phases & filter states
    double crank_phase_ = 0.0;
    double sub_phase_ = 0.0;
    double turbo_phase_ = 0.0;
    double screech_phase_ = 0.0;
    float lp_state_ = 0.0f;
    float bass_lp_state_ = 0.0f;

    // Transient envelopes
    float smooth_rpm_ = 900.0f;
    float smooth_throttle_ = 0.0f;
    float backfire_env_ = 0.0f;
    float bov_env_ = 0.0f;
    float bov_flutter_phase_ = 0.0f;
    float explosion_env_ = 0.0f;
    float ui_click_env_ = 0.0f;
    uint32_t rng_state_ = 0x13579BDFu;
};

}  // namespace drag
