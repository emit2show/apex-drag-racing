#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace drag {

enum class PopCause : int { LIFT = 0, SHIFT = 1, DOWNSHIFT = 2 };

struct ExhaustPop {
    float at = 0.0f;        // seconds since the run of pops started
    float strength = 0.0f;  // 0.2 = a tick in the pipe, 1.5 = a gunshot
};

// The pops that follow one lift of the throttle. Both the sound and the flames draw the same run from the same number, so
// every bang that is heard is also seen, and no two runs are alike: sometimes a single shot, sometimes a long crackle,
// now and then nothing at all.
class ExhaustPopRun {
public:
    // crackle: 0 = factory map and silencer, 1 = race map with a straight pipe. revs: share of the redline
    void Start(uint32_t seed, PopCause cause, float crackle, float revs) {
        dice_ = seed * 2654435761u + 0x9E3779B9u;
        if (dice_ == 0) dice_ = 1;
        for (int i = 0; i < 4; ++i) Roll();
        count_ = 0;
        next_ = 0;
        clock_ = 0.0f;
        const float heat = std::clamp(crackle, 0.0f, 1.0f) * (0.55f + 0.45f * std::clamp(revs, 0.0f, 1.0f));
        const float mood = Roll();
        int want = 0;
        if (cause == PopCause::LIFT) {
            if (crackle < 0.08f) want = mood < 0.22f ? 1 : 0;       // a factory car hardly ever does
            else if (mood > 0.10f * (1.0f - crackle)) want = 1 + static_cast<int>(heat * (1.5f + 19.0f * std::pow(Roll(), 1.7f)));
        } else {
            const float often = cause == PopCause::SHIFT ? 0.10f + 0.85f * heat : 0.15f + 0.80f * heat;
            if (mood < often) want = 1 + static_cast<int>(Roll() * (cause == PopCause::SHIFT ? 2.6f : 4.2f) * heat);
        }
        want = std::min(want, static_cast<int>(pops_.size()));
        const float level = 0.30f + 0.80f * heat;
        float at = cause == PopCause::LIFT ? 0.03f + 0.22f * Roll() * Roll() : 0.01f + 0.04f * Roll();
        int in_group = 1 + static_cast<int>(Roll() * 5.0f);
        const bool one_big = Roll() < 0.35f;
        const int big = static_cast<int>(Roll() * static_cast<float>(want));
        for (int i = 0; i < want; ++i) {
            const float r = Roll();
            float s = level * (0.32f + 0.95f * r * r) * (1.0f - 0.35f * static_cast<float>(i) / static_cast<float>(want));
            if (one_big && i == big) s = level * (1.15f + 0.45f * Roll());
            pops_[static_cast<size_t>(count_++)] = ExhaustPop{at, std::max(0.18f, s)};
            if (--in_group > 0) {
                at += 0.026f + 0.060f * Roll();                   // machine gun
            } else {
                at += 0.09f + 0.34f * Roll() * Roll();              // a breath before the next burst
                in_group = 1 + static_cast<int>(Roll() * 6.0f);
            }
        }
    }
    void Stop() { count_ = next_ = 0; }
    bool Running() const { return next_ < count_; }
    // Strength of the pop that falls inside this step, 0 when there is none
    float Step(float dt) {
        if (next_ >= count_) return 0.0f;
        clock_ += dt;
        float loudest = 0.0f;
        while (next_ < count_ && pops_[static_cast<size_t>(next_)].at <= clock_) loudest = std::max(loudest, pops_[static_cast<size_t>(next_++)].strength);
        return loudest;
    }
    int Count() const { return count_; }
    const ExhaustPop& At(int i) const { return pops_[static_cast<size_t>(i)]; }

private:
    float Roll() {
        dice_ ^= dice_ << 13;
        dice_ ^= dice_ >> 17;
        dice_ ^= dice_ << 5;
        return static_cast<float>(dice_ >> 8) / 16777216.0f;
    }

    std::array<ExhaustPop, 24> pops_{};
    int count_ = 0;
    int next_ = 0;
    float clock_ = 0.0f;
    uint32_t dice_ = 1;
};

}  // namespace drag
