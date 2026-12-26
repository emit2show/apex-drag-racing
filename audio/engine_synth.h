#pragma once

#include "engine_voice.h"
#include <raylib.h>
#include <cstdint>
#include <vector>

namespace drag {

struct SynthControlParams {
    EngineSoundState engine;
    EngineSoundState rival;
    float rival_distance_m = 0.0f;  // ahead of the player when positive
    float tire_slip = 0.0f;
    float tire_slide_mps = 0.0f;    // speed of the tread over the asphalt
    float speed_mps = 0.0f;
    bool nitro_active = false;
    float rain = 0.0f;              // 0..1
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
    void SynthesizeSamples(int16_t* stereo_out, int num_frames);
    void SetMasterVolume(float vol) { master_volume_ = vol; }

private:

    bool initialized_ = false;
#ifdef __SWITCH__
    uint32_t sdl_audio_dev_ = 0;
#else
    AudioStream stream_{};
#endif
    std::vector<int16_t> pcm_buffer_;

    SynthControlParams params_{};
    float master_volume_ = 0.65f;

    EngineVoice player_voice_{0x13579BDFu};
    EngineVoice rival_voice_{0x2468ACE1u};
    TireVoice tires_;
    SoundNoise noise_{0x0BADF00Du};
    float rival_gain_ = 0.0f;
    float rival_pan_ = 0.5f;
    float wind_ = 0.0f, wind_lp_ = 0.0f, wind_slow_ = 0.0f;
    float rain_ = 0.0f, rain_lp_ = 0.0f, drop_env_ = 0.0f;
    float nitro_level_ = 0.0f, nitro_lp_ = 0.0f;

    // One-shot effects
    float backfire_env_ = 0.0f;
    float bov_env_ = 0.0f;
    float bov_flutter_phase_ = 0.0f;
    float explosion_env_ = 0.0f;
    float ui_click_env_ = 0.0f;
    float backfire_lp_ = 0.0f;
    float explosion_lp_ = 0.0f;
    float bov_lp_ = 0.0f;
};

}  // namespace drag
