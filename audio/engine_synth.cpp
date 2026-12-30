#include "engine_synth.h"

#ifdef __SWITCH__
#include <SDL2/SDL.h>
#endif

#include <algorithm>
#include <cmath>

namespace drag {

#ifndef __SWITCH__
namespace {
EngineAudioSynth* g_playing = nullptr;  // raylib calls back without saying for whom
}

void EngineAudioSynth::FillStream(void* buffer, unsigned int frames) {
    if (g_playing == nullptr) return;
    g_playing->SynthesizeSamples(static_cast<int16_t*>(buffer), static_cast<int>(frames));
    g_playing->blocks_.fetch_add(1);
}
#endif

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

    stream_ = LoadAudioStream(kSampleRate, 16, 2);
    g_playing = this;
    SetAudioStreamCallback(stream_, FillStream);
    PlayAudioStream(stream_);
    blocks_seen_ = blocks_.load();
    last_block_time_ = GetTime();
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
    g_playing = nullptr;
#endif
    initialized_ = false;
}

void EngineAudioSynth::SetParams(const SynthControlParams& params) {
    const std::lock_guard<std::mutex> lock(requests_mutex_);
    requests_.params = params;
}

void EngineAudioSynth::SetLevels(const SoundLevels& levels) {
    const std::lock_guard<std::mutex> lock(requests_mutex_);
    requests_.levels = levels;
}

void EngineAudioSynth::SetMusic(float level) {
    const std::lock_guard<std::mutex> lock(requests_mutex_);
    requests_.music = level;
}

void EngineAudioSynth::TakeRequests() {
    const std::lock_guard<std::mutex> lock(requests_mutex_);
    params_ = requests_.params;
    levels_ = requests_.levels;
    music_.SetLevel(requests_.music * levels_.music);
    backfire_env_ = std::max(backfire_env_, requests_.backfire);
    if (requests_.bov > 0.0f) {
        bov_env_ = std::max(bov_env_, requests_.bov);
        bov_flutter_phase_ = 0.0f;
        bov_tone_phase_ = 0.0f;
        bov_style_active_ = params_.engine.bov_style;
    }
    if (requests_.explosion) explosion_env_ = 1.6f;
    if (requests_.click) ui_click_env_ = 0.35f;
    if (requests_.shift > 0.0f) {
        shift_env_ = requests_.shift;
        shift_phase_ = 0.0f;
    }
    cheer_ = std::max(cheer_, requests_.cheer);
    if (requests_.tone >= 0) {
        tone_kind_ = requests_.tone;
        tone_left_ = tone_kind_ == static_cast<int>(Tone::READY) ? 5300 : (tone_kind_ == static_cast<int>(Tone::GO) ? 17600 : 11500);
        tone_env_ = 0.0f;
    }
    requests_.shift = 0.0f;
    requests_.cheer = 0.0f;
    requests_.tone = -1;
    requests_.backfire = 0.0f;
    requests_.bov = 0.0f;
    requests_.explosion = false;
    requests_.click = false;
}

void EngineAudioSynth::TriggerBackfire(float strength) {
    const std::lock_guard<std::mutex> lock(requests_mutex_);
    requests_.backfire = std::max(requests_.backfire, std::clamp(strength, 0.2f, 1.4f));
}

void EngineAudioSynth::TriggerBOV(float strength) {
    const std::lock_guard<std::mutex> lock(requests_mutex_);
    requests_.bov = std::max(requests_.bov, std::clamp(strength, 0.2f, 1.2f));
}

void EngineAudioSynth::TriggerEngineExplosion() {
    const std::lock_guard<std::mutex> lock(requests_mutex_);
    requests_.explosion = true;
}

void EngineAudioSynth::TriggerUiClick() {
    const std::lock_guard<std::mutex> lock(requests_mutex_);
    requests_.click = true;
}

void EngineAudioSynth::TriggerTone(Tone tone) {
    const std::lock_guard<std::mutex> lock(requests_mutex_);
    requests_.tone = static_cast<int>(tone);
}

void EngineAudioSynth::TriggerShift(float strength) {
    const std::lock_guard<std::mutex> lock(requests_mutex_);
    requests_.shift = std::clamp(strength, 0.1f, 1.0f);
}

void EngineAudioSynth::TriggerCheer(float strength) {
    const std::lock_guard<std::mutex> lock(requests_mutex_);
    requests_.cheer = std::max(requests_.cheer, std::clamp(strength, 0.0f, 1.0f));
}

void EngineAudioSynth::SynthesizeSamples(int16_t* stereo_out, int num_frames) {
    TakeRequests();
    player_voice_.SetState(params_.engine);
    rival_voice_.SetState(params_.rival);
    player_voice_.SetLevels(levels_);
    rival_voice_.SetLevels(levels_);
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
        const float rubber = tires_.Render() * levels_.tires;
        left += rubber * 0.62f;
        right += rubber * 0.50f;

        // Air rushing past, with slow gusts
        const float v = std::clamp(params_.speed_mps / 95.0f, 0.0f, 1.2f);
        wind_ += (v * v - wind_) * 0.0004f;
        wind_slow_ += (white * 6.0f - wind_slow_) * 0.00012f;
        wind_lp_ += (white - wind_lp_) * (0.02f + 0.05f * wind_);
        const float air = wind_lp_ * wind_ * (0.55f + 0.35f * std::clamp(wind_slow_, -1.0f, 1.0f));
        left += air * levels_.world;
        right += air * levels_.world;

        // Rain: a steady hiss, and the odd heavier drop on the bodywork
        rain_ += (params_.rain - rain_) * 0.0002f;
        if (rain_ > 0.002f) {
            rain_lp_ += (white - rain_lp_) * 0.45f;
            if (white > 0.9992f) drop_env_ = 0.5f;
            drop_env_ *= 0.994f;
            left += ((white - rain_lp_) * 0.060f + rain_lp_ * drop_env_ * 0.20f) * rain_ * levels_.world;
            right += ((white - rain_lp_) * 0.052f + rain_lp_ * drop_env_ * 0.14f) * rain_ * levels_.world;
        }

        nitro_level_ += ((params_.nitro_active ? 1.0f : 0.0f) - nitro_level_) * 0.0015f;
        if (nitro_level_ > 0.001f) {
            nitro_lp_ += (white - nitro_lp_) * 0.35f;
            right += (white - nitro_lp_) * nitro_level_ * 0.13f * levels_.engine;
            left += (white - nitro_lp_) * nitro_level_ * 0.07f * levels_.engine;
        }

        // The stands: many voices at once, that swell now and then and rise when something happens
        crowd_ += (params_.crowd - crowd_) * 0.00008f;
        cheer_ *= 0.999985f;
        if (crowd_ > 0.002f || cheer_ > 0.002f) {
            crowd_slow_ += (white * 9.0f - crowd_slow_) * 0.00006f;
            crowd_slow2_ += (white * 14.0f - crowd_slow2_) * 0.0009f;
            const float loud = crowd_ * 0.35f + cheer_ * (0.9f + 0.25f * std::clamp(crowd_slow2_, -1.0f, 1.0f));
            crowd_lp_ += (white - crowd_lp_) * (0.10f + 0.10f * cheer_);
            crowd_lp2_ += (crowd_lp_ - crowd_lp2_) * 0.16f;
            crowd_hp_ += (crowd_lp2_ - crowd_hp_) * 0.045f;
            const float voices = (crowd_lp2_ - crowd_hp_) * loud * (0.75f + 0.35f * std::clamp(crowd_slow_, -1.0f, 1.0f)) * levels_.world;
            left += voices * 0.62f;
            right += voices * 0.55f;
        }
        music_.Render(left, right);

        float effects = 0.0f;
        // A gear going in: the thump of the box and the ring of the dogs
        if (shift_env_ > 0.002f) {
            shift_phase_ += 78.0f / static_cast<float>(kSampleRate);
            shift_lp_ += (white - shift_lp_) * 0.30f;
            effects += (std::sin(shift_phase_ * 6.2831853f) * shift_env_ * 0.30f + (white - shift_lp_) * shift_env_ * shift_env_ * shift_env_ * 0.22f) * levels_.gears;
            shift_env_ *= 0.99865f;
        } else {
            shift_env_ = 0.0f;
        }
        if (tone_left_ > 0) {
            --tone_left_;
            tone_env_ += ((tone_left_ > 900 ? 1.0f : 0.0f) - tone_env_) * 0.012f;
            const bool horn = tone_kind_ == static_cast<int>(Tone::HORN);
            const float f1 = horn ? 415.0f : (tone_kind_ == static_cast<int>(Tone::GO) ? 1320.0f : 660.0f);
            tone_phase_ += f1 / static_cast<float>(kSampleRate);
            tone_phase_ -= std::floor(tone_phase_);
            tone_phase2_ += (horn ? 523.0f : f1 * 2.0f) / static_cast<float>(kSampleRate);
            tone_phase2_ -= std::floor(tone_phase2_);
            if (horn) {
                tone_lp_ += (((tone_phase_ < 0.42f ? 1.0f : -1.0f) + (tone_phase2_ < 0.42f ? 1.0f : -1.0f)) - tone_lp_) * 0.24f;
                effects += tone_lp_ * tone_env_ * 0.14f * levels_.effects;
            } else {
                effects += (std::sin(tone_phase_ * 6.2831853f) + 0.25f * std::sin(tone_phase2_ * 6.2831853f)) * tone_env_ * 0.13f * levels_.effects;
            }
        }
        // Blow-off valve: 0 = classic psssh, 1 = compressor-surge flutter (stu-tu-tu!), 2 = sharp race whistle
        if (bov_env_ > 0.002f) {
            bov_lp_ += (white - bov_lp_) * (bov_style_active_ == 2 ? 0.25f : 0.42f);
            const float air_hiss = bov_lp_ * 0.65f + (white - bov_lp_) * 0.55f;
            if (bov_style_active_ == 1) {
                // Iconic turbo flutter: slowing compressor-blade surge bursts (stu-tu-tu-tu!)
                const float rate_hz = 13.5f + 9.5f * bov_env_;
                bov_flutter_phase_ += rate_hz / static_cast<float>(kSampleRate);
                bov_flutter_phase_ -= std::floor(bov_flutter_phase_);
                const float burst = bov_flutter_phase_ < 0.48f ? std::sin(bov_flutter_phase_ / 0.48f * 3.14159265f) : 0.08f;
                bov_tone_phase_ += (1650.0f + 1150.0f * bov_env_) / static_cast<float>(kSampleRate);
                bov_tone_phase_ -= std::floor(bov_tone_phase_);
                const float blade = std::sin(bov_tone_phase_ * 6.2831853f) * 0.34f;
                effects += (air_hiss * 0.90f + blade) * bov_env_ * burst * 0.42f * levels_.turbo;
                bov_env_ *= 0.99990f;
            } else if (bov_style_active_ == 2) {
                // High-pitched race titanium blow-off whistle
                bov_tone_phase_ += (3500.0f + 1900.0f * bov_env_) / static_cast<float>(kSampleRate);
                bov_tone_phase_ -= std::floor(bov_tone_phase_);
                const float whistle = std::sin(bov_tone_phase_ * 6.2831853f) * 0.42f;
                effects += (air_hiss * 0.55f + whistle) * bov_env_ * 0.36f * levels_.turbo;
                bov_env_ *= 0.99982f;
            } else {
                // Classic atmospheric Psssh release
                effects += air_hiss * bov_env_ * 0.34f * levels_.turbo;
                bov_env_ *= 0.99980f;
            }
        } else {
            bov_env_ = 0.0f;
        }
        // Backfire: a dull thump with a sharp edge
        if (backfire_env_ > 0.002f) {
            backfire_lp_ += (white * 3.0f - backfire_lp_) * 0.07f;
            effects += std::tanh(backfire_lp_ * 2.2f * backfire_env_ + white * backfire_env_ * backfire_env_ * 0.9f) * backfire_env_ * 0.52f * levels_.effects;
            backfire_env_ *= 0.9988f;
        } else {
            backfire_env_ = 0.0f;
        }
        if (explosion_env_ > 0.002f) {
            explosion_lp_ += (white * 4.0f - explosion_lp_) * 0.035f;
            effects += std::tanh((explosion_lp_ * 3.0f + white * 0.6f * explosion_env_) * explosion_env_) * 0.75f * levels_.engine;
            explosion_env_ *= 0.99994f;
        } else {
            explosion_env_ = 0.0f;
        }
        if (ui_click_env_ > 0.002f) {
            effects += std::sin(ui_click_env_ * 140.0f) * ui_click_env_ * 0.35f * levels_.effects;
            ui_click_env_ *= 0.992f;
        } else {
            ui_click_env_ = 0.0f;
        }

        // Gentle limiter, so a burnout next to a rival never turns into harsh digital clipping
        auto finish = [&](float x) {
            x = std::tanh((x + effects) * master_volume_ * levels_.master * 1.35f) * 0.96f;
            return static_cast<int16_t>(x * 32700.0f);
        };
        stereo_out[i * 2] = finish(left);
        stereo_out[i * 2 + 1] = finish(right);
    }
}

void EngineAudioSynth::UpdateStream() {
#ifdef __SWITCH__
    if (!initialized_ || sdl_audio_dev_ == 0) return;
    const uint32_t chunk_bytes = static_cast<uint32_t>(kChunkSamples * 2 * sizeof(int16_t));
    const uint32_t target_queued_bytes = chunk_bytes * 3u;
    int guard = 0;
    while (SDL_GetQueuedAudioSize(sdl_audio_dev_) < target_queued_bytes && guard < 4) {
        SynthesizeSamples(pcm_buffer_.data(), kChunkSamples);
        SDL_QueueAudio(sdl_audio_dev_, pcm_buffer_.data(), chunk_bytes);
        ++guard;
    }
#else
    // Android refuses the sound to a game opened right after being installed, and takes it away on some calls and
    // changes of headphones
    constexpr int kMaxTries = 12;
    const double now = GetTime();
    const bool was_away = now - last_update_time_ > 0.5;
    last_update_time_ = now;
    const uint32_t blocks = blocks_.load();
    if (blocks != blocks_seen_ || was_away) {
        if (blocks != blocks_seen_) tries_ = 0;
        blocks_seen_ = blocks;
        last_block_time_ = now;
    }
    const bool silent = !initialized_ || now - last_block_time_ > 2.0;
    if (!silent || now < next_try_time_ || tries_ >= kMaxTries) return;
    Shutdown();
    ++tries_;
    next_try_time_ = now + 1.0 + tries_;
    Initialize();
#endif
}

}  // namespace drag
