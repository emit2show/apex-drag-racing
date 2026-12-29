#pragma once

#include "drag_physics.h"
#include <array>
#include <vector>

namespace drag {

// Keeps every picture of a race, from the lights to the last car over the line, to show it again at any speed
class RunRecorder {
public:
    void Clear();
    void Add(const DragRaceSession& session, float dt);

    bool Empty() const { return frames_.size() < 2; }
    float Length() const { return frames_.empty() ? 0.0f : frames_.back().time; }
    size_t IndexAt(float time) const;           // of the last picture taken by then
    RaceFrame At(float time) const;             // the pictures around it, mixed, so slow motion stays smooth
    float LaunchTime() const { return launch_; }
    float RivalFinishTime() const { return rival_finish_; }
    size_t Count() const { return frames_.size(); }
    const RaceFrame& Frame(size_t i) const { return frames_[i].frame; }
    float FinishTime() const { return finish_; }  // of the player, below 0 if he never got there

private:
    struct Stamped {
        float time = 0.0f;
        RaceFrame frame;
    };
    std::vector<Stamped> frames_;
    float time_ = 0.0f;
    float waited_ = 0.0f;       // since the last picture that was kept
    std::array<VehicleSimState, 2> bangs_{};   // what happened in the ones that were not
    float launch_ = -1.0f;
    float finish_ = -1.0f;
    float rival_finish_ = -1.0f;
};

}  // namespace drag
