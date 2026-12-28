#pragma once

#include "relay_link.h"

#include <memory>
#include <string>
#include <vector>

namespace drag {

// Who else is around: how many have the game open, how many are racing online, and the races that anybody may enter.
// The server tells it by itself whenever it changes. Nothing here blocks: call Update() every frame.
class RaceList {
public:
    struct Race {
        std::string code, name, device, car, grade, version;
    };

    void Update(const std::string& server);         // calls, and calls again if the line falls. Empty = nowhere to call
    void Stop();
    bool Known() const { return known_; }
    int Online() const { return online_; }          // with us
    int Racing() const { return racing_; }
    const std::vector<Race>& Races() const { return races_; }

private:
    void Read(const std::string& text);

    std::unique_ptr<RelayLink> link_;
    double again_at_ = 0.0;
    double patience_ = 5.0;                         // seconds until the next try, longer each time
    bool known_ = false;
    int online_ = 0, racing_ = 0;
    std::vector<Race> races_;
};

}  // namespace drag
