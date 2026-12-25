#include "engine_synth.h"

#ifdef __SWITCH__
#include <SDL2/SDL.h>
#endif

#include <algorithm>
#include <cmath>

namespace drag {

namespace {
constexpr double kTwoPi = 6.283185307179586;
}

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

float EngineAudioSynth::NextNoise() {
    rng_state_ ^= rng_state_ << 13;
    rng_state_ ^= rng_state_ >> 17;
    rng_state_ ^= rng_state_ << 5;
    return (static_cast<float>(rng_state_ & 0xFFFFu) / 32767.5f) - 1.0f;
}

void EngineAudioSynth::SynthesizeSamples(int16_t* stereo_out, int num_frames) {
    const float inv_sr = 1.0f / static_cast<float>(kSampleRate);
    const int cyl = std::max(2, params_.profile.cylinders);

    for (int i = 0; i < num_frames; ++i) {
            smooth_rpm_ += (params_.rpm - smooth_rpm_) * 0.0035f;
            smooth_throttle_ += (params_.throttle - smooth_throttle_) * 0.0045f;

            float sample = 0.0f;

            if (params_.active && smooth_rpm_ > 120.0f) {
                // Firing fundamental frequency: (RPM / 60) * (cylinders / 2) for 4-stroke, scaled by layout multiplier
                double rev_hz = static_cast<double>(smooth_rpm_) / 60.0;
                double fire_hz = rev_hz * (static_cast<double>(cyl) * 0.5) * static_cast<double>(params_.profile.freq_mult * 0.78f);

                crank_phase_ += (kTwoPi * fire_hz) * inv_sr;
                if (crank_phase_ > kTwoPi * 8.0) crank_phase_ -= kTwoPi * 8.0;

                sub_phase_ += (kTwoPi * rev_hz) * inv_sr;
                if (sub_phase_ > kTwoPi * 8.0) sub_phase_ -= kTwoPi * 8.0;

                // Harmonic combustion pulse synthesis
                float h1 = static_cast<float>(std::sin(crank_phase_));
                float h2 = static_cast<float>(std::sin(crank_phase_ * 2.0 + 0.4));
                float h3 = static_cast<float>(std::sin(crank_phase_ * 3.0 + 0.9));
                float saw = static_cast<float>(std::fmod(crank_phase_ / kTwoPi, 1.0) * 2.0 - 1.0);

                // Unevenness / cross-plane V8 / Boxer / Rotary brap modulation
                float uneven = static_cast<float>(std::sin(sub_phase_ * 1.5) * std::cos(sub_phase_ * 0.5));
                float rumble_wave = static_cast<float>(std::sin(crank_phase_ * 0.5)) * (0.4f + 0.6f * uneven);

                // Rotary idle "brap-brap-brap" lope below 1800 RPM
                float lope = 1.0f;
                if (cyl == 3 && smooth_rpm_ < 1750.0f && smooth_throttle_ < 0.25f) {
                    lope = 0.55f + 0.45f * static_cast<float>(std::sin(sub_phase_ * 0.35));
                }

                float load = 0.34f + 0.66f * smooth_throttle_;
                if (params_.rev_limiter_cut) load *= 0.18f;

                float core = h1 * 0.48f
                           + h2 * (0.24f + params_.profile.rasp * 0.20f)
                           + h3 * (params_.profile.rasp * 0.22f)
                           + saw * (params_.profile.rasp * 0.20f * load)
                           + rumble_wave * (params_.profile.rumble * 0.52f)
                           + uneven * (params_.profile.unevenness * 0.25f);

                // Upgraded exhaust adds deeper sub-bass chest punch & louder growl
                bass_lp_state_ += 0.035f * ((h1 + rumble_wave) - bass_lp_state_);
                core += bass_lp_state_ * (0.28f + params_.exhaust_bass * 0.72f);

                // Soft tube saturation for warm exhaust character
                core = std::tanh(core * (1.15f + load * 0.95f + params_.exhaust_bass * 0.45f)) * lope;

                // Dynamic low-pass filter opening with RPM & throttle
                float rpm_norm = std::clamp(smooth_rpm_ / std::max(3000.0f, params_.redline_rpm), 0.0f, 1.2f);
                float cutoff = std::clamp(0.10f + rpm_norm * 0.38f + smooth_throttle_ * 0.22f, 0.08f, 0.82f);
                lp_state_ += cutoff * (core - lp_state_);

                // Mechanical intake / valvetrain whine
                float noise = NextNoise();
                float air_rush = noise * (0.04f + 0.09f * smooth_throttle_ * rpm_norm);

                sample += (lp_state_ * (0.42f + 0.22f * load) + air_rush);

                // Turbo whistle / Supercharger whine
                if (params_.boost_bar > 0.05f) {
                    double whistle_hz = 1650.0 + static_cast<double>(params_.boost_bar) * 1450.0 + rev_hz * 11.0;
                    turbo_phase_ += (kTwoPi * whistle_hz) * inv_sr;
                    if (turbo_phase_ > kTwoPi) turbo_phase_ -= kTwoPi;
                    float whistle = static_cast<float>(std::sin(turbo_phase_)) * 0.65f + noise * 0.35f;
                    float gain = std::clamp(params_.boost_bar / 2.2f, 0.0f, 1.0f) * params_.whistle_gain * 0.20f;
                    sample += whistle * gain;
                }

                // Nitrous hiss
                if (params_.nitro_active) {
                    sample += noise * 0.14f;
                }

                // Tire screech during burnout or wheelspin
                if (params_.tire_slip > 0.12f) {
                    double screech_hz = 740.0 + static_cast<double>(std::min(2.0f, params_.tire_slip)) * 310.0;
                    screech_phase_ += (kTwoPi * screech_hz) * inv_sr;
                    if (screech_phase_ > kTwoPi) screech_phase_ -= kTwoPi;
                    float fm = static_cast<float>(std::sin(screech_phase_ + noise * 0.9f));
                    float slip_gain = std::clamp(params_.tire_slip * 0.22f, 0.0f, 0.26f);
                    sample += (fm * 0.72f + noise * 0.28f) * slip_gain;
                }
            }

            // Blow-Off Valve (BOV) & Turbo Flutter ("stu-tu-tu")
            if (bov_env_ > 0.002f) {
                bov_flutter_phase_ += 22.0f * inv_sr;
                float flutter = 0.58f + 0.42f * std::sin(bov_flutter_phase_ * 6.28318f);
                sample += NextNoise() * bov_env_ * flutter * 0.34f;
                bov_env_ *= 0.99905f;
            } else {
                bov_env_ = 0.0f;
            }

            // Exhaust Backfire Bang!
            if (backfire_env_ > 0.002f) {
                float bang = std::tanh(NextNoise() * 3.2f * backfire_env_) * backfire_env_;
                sample += bang * 0.58f;
                backfire_env_ *= 0.9978f;
            } else {
                backfire_env_ = 0.0f;
            }

            // Catastrophic Engine Blow Explosion!
            if (explosion_env_ > 0.002f) {
                float boom = std::tanh((NextNoise() * 2.5f + static_cast<float>(std::sin(sub_phase_ * 0.4))) * explosion_env_);
                sample += boom * 0.75f;
                explosion_env_ *= 0.99945f;
            } else {
                explosion_env_ = 0.0f;
            }

            // Clean UI feedback click
            if (ui_click_env_ > 0.002f) {
                sample += static_cast<float>(std::sin(ui_click_env_ * 140.0f)) * ui_click_env_ * 0.35f;
                ui_click_env_ *= 0.992f;
            } else {
                ui_click_env_ = 0.0f;
            }

            float out = std::clamp(sample * master_volume_, -0.96f, 0.96f);
            int16_t pcm = static_cast<int16_t>(out * 32760.0f);
            stereo_out[i * 2] = pcm;
            stereo_out[i * 2 + 1] = pcm;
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
