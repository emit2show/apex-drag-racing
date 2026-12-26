#include "engine_synth.h"

#ifdef __SWITCH__
#include <SDL2/SDL.h>
#endif

#include <algorithm>
#include <cmath>

namespace drag {

bool EngineAudioSynth::Initialize() {
    if (initialized_) return true;
#ifdef __SWITCH__
    if ((SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO) == 0) {
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
            return false;
        }
    }
    SDL_AudioSpec want{};
    SDL_AudioSpec have{};
    want.freq = kSampleRate;
    want.format = AUDIO_S16LSB;
    want.channels = 2;
    want.samples = kChunkSamples;
    want.callback = nullptr;  // Push via SDL_QueueAudio inside UpdateStream()
    sdl_audio_dev_ = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (sdl_audio_dev_ == 0) {
        return false;
    }
    pcm_buffer_.resize(kChunkSamples * 2, 0);
    SDL_PauseAudioDevice(sdl_audio_dev_, 0);
    initialized_ = true;
    return true;
#else
    InitAudioDevice();
    if (!IsAudioDeviceReady()) {
        return false;
    }

    SetAudioStreamBufferSizeDefault(kChunkSamples);
    stream_ = LoadAudioStream(kSampleRate, 16, 2);
    PlayAudioStream(stream_);
    pcm_buffer_.resize(kChunkSamples * 2, 0);
    initialized_ = true;
    return true;
#endif
}

void EngineAudioSynth::Shutdown() {
    if (!initialized_) return;
#ifdef __SWITCH__
    if (sdl_audio_dev_ != 0) {
        SDL_ClearQueuedAudio(sdl_audio_dev_);
        SDL_CloseAudioDevice(sdl_audio_dev_);
        sdl_audio_dev_ = 0;
    }
#else
    StopAudioStream(stream_);
    UnloadAudioStream(stream_);
    CloseAudioDevice();
#endif
    initialized_ = false;
}

void EngineAudioSynth::SetParams(const SynthControlParams& params) {
    params_ = params;
}

void EngineAudioSynth::TriggerBackfire(float strength) {
    backfire_env_ = std::max(backfire_env_, std::clamp(strength, 0.2f, 1.4f));
}

void EngineAudioSynth::TriggerBOV(float strength) {
    bov_env_ = std::max(bov_env_, std::clamp(strength, 0.2f, 1.2f));
    bov_flutter_phase_ = 0.0f;
}

void EngineAudioSynth::TriggerEngineExplosion() {
    explosion_env_ = 1.6f;
}

void EngineAudioSynth::TriggerUiClick() {
    ui_click_env_ = 0.35f;
}

void EngineAudioSynth::SynthesizeSamples(int16_t* stereo_out, int num_frames) {
    player_voice_.SetState(params_.engine);
    rival_voice_.SetState(params_.rival);
    tires_.Set(params_.tire_slip, params_.tire_slide_mps);
    const float gap = std::abs(params_.rival_distance_m);
    const float rival_gain = 0.46f / (1.0f + gap * 0.055f);
    const float rival_pan = std::clamp(0.5f + params_.rival_distance_m * 0.035f, 0.12f, 0.88f);

    for (int i = 0; i < num_frames; ++i) {
        float left = 0.0f;
        float right = 0.0f;
        player_voice_.Render(left, right);
        left *= 0.92f;
        right *= 0.92f;

        rival_gain_ += (rival_gain - rival_gain_) * 0.0008f;
        rival_pan_ += (rival_pan - rival_pan_) * 0.0008f;
        float rl = 0.0f;
        float rr = 0.0f;
        rival_voice_.Render(rl, rr);
        const float rival = (rl + rr) * 0.5f * rival_gain_;
        left += rival * (1.25f - rival_pan_);
        right += rival * (0.25f + rival_pan_);

        const float white = noise_.Next();
        const float rubber = tires_.Render();
        left += rubber * 0.62f;
        right += rubber * 0.50f;

        // Air rushing past, with slow gusts
        const float v = std::clamp(params_.speed_mps / 95.0f, 0.0f, 1.2f);
        wind_ += (v * v - wind_) * 0.0004f;
        wind_slow_ += (white * 6.0f - wind_slow_) * 0.00012f;
        wind_lp_ += (white - wind_lp_) * (0.02f + 0.05f * wind_);
        const float air = wind_lp_ * wind_ * (0.55f + 0.35f * std::clamp(wind_slow_, -1.0f, 1.0f));
        left += air;
        right += air;

        // Rain: a steady hiss, and the odd heavier drop on the bodywork
        rain_ += (params_.rain - rain_) * 0.0002f;
        if (rain_ > 0.002f) {
            rain_lp_ += (white - rain_lp_) * 0.45f;
            if (white > 0.9992f) drop_env_ = 0.5f;
            drop_env_ *= 0.994f;
            left += ((white - rain_lp_) * 0.060f + rain_lp_ * drop_env_ * 0.20f) * rain_;
            right += ((white - rain_lp_) * 0.052f + rain_lp_ * drop_env_ * 0.14f) * rain_;
        }

        nitro_level_ += ((params_.nitro_active ? 1.0f : 0.0f) - nitro_level_) * 0.0015f;
        if (nitro_level_ > 0.001f) {
            nitro_lp_ += (white - nitro_lp_) * 0.35f;
            right += (white - nitro_lp_) * nitro_level_ * 0.13f;
            left += (white - nitro_lp_) * nitro_level_ * 0.07f;
        }

        float effects = 0.0f;
        // Blow-off valve: pressurised air chopped by the compressor
        if (bov_env_ > 0.002f) {
            bov_flutter_phase_ += 26.0f / static_cast<float>(kSampleRate);
            bov_flutter_phase_ -= std::floor(bov_flutter_phase_);
            const float chop = bov_flutter_phase_ < 0.55f ? 1.0f : 0.28f;
            bov_lp_ += (white - bov_lp_) * 0.42f;
            effects += (bov_lp_ * 0.7f + (white - bov_lp_) * 0.5f) * bov_env_ * chop * 0.30f;
            bov_env_ *= 0.99985f;
        } else {
            bov_env_ = 0.0f;
        }
        // Backfire: a dull thump with a sharp edge
        if (backfire_env_ > 0.002f) {
            backfire_lp_ += (white * 3.0f - backfire_lp_) * 0.07f;
            effects += std::tanh(backfire_lp_ * 2.2f * backfire_env_ + white * backfire_env_ * backfire_env_ * 0.9f) * backfire_env_ * 0.52f;
            backfire_env_ *= 0.9988f;
        } else {
            backfire_env_ = 0.0f;
        }
        if (explosion_env_ > 0.002f) {
            explosion_lp_ += (white * 4.0f - explosion_lp_) * 0.035f;
            effects += std::tanh((explosion_lp_ * 3.0f + white * 0.6f * explosion_env_) * explosion_env_) * 0.75f;
            explosion_env_ *= 0.99994f;
        } else {
            explosion_env_ = 0.0f;
        }
        if (ui_click_env_ > 0.002f) {
            effects += std::sin(ui_click_env_ * 140.0f) * ui_click_env_ * 0.35f;
            ui_click_env_ *= 0.992f;
        } else {
            ui_click_env_ = 0.0f;
        }

        // Gentle limiter, so a burnout next to a rival never turns into harsh digital clipping
        auto finish = [&](float x) {
            x = std::tanh((x + effects) * master_volume_ * 1.35f) * 0.96f;
            return static_cast<int16_t>(x * 32700.0f);
        };
        stereo_out[i * 2] = finish(left);
        stereo_out[i * 2 + 1] = finish(right);
    }
}

void EngineAudioSynth::UpdateStream() {
    if (!initialized_) return;

#ifdef __SWITCH__
    if (sdl_audio_dev_ == 0) return;
    const uint32_t chunk_bytes = static_cast<uint32_t>(kChunkSamples * 2 * sizeof(int16_t));
    const uint32_t target_queued_bytes = chunk_bytes * 3u;
    int guard = 0;
    while (SDL_GetQueuedAudioSize(sdl_audio_dev_) < target_queued_bytes && guard < 4) {
        SynthesizeSamples(pcm_buffer_.data(), kChunkSamples);
        SDL_QueueAudio(sdl_audio_dev_, pcm_buffer_.data(), chunk_bytes);
        ++guard;
    }
#else
    while (IsAudioStreamProcessed(stream_)) {
        SynthesizeSamples(pcm_buffer_.data(), kChunkSamples);
        UpdateAudioStream(stream_, pcm_buffer_.data(), kChunkSamples);
    }
#endif
}

}  // namespace drag
