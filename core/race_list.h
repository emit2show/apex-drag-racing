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

    // Calls, and calls again if the line falls. Empty = nowhere to call. `looking`: the list is on the screen
    void Update(const std::string& server, bool looking);
    void Stop();
    void Refresh();                                 // a new line, for who does not trust the old one
    bool Asking() const { return asking_; }         // refreshed, and no answer yet
    bool Known() const { return known_; }
    int Online() const { return online_; }          // with us
    int Racing() const { return racing_; }
    const std::vector<Race>& Races() const { return races_; }

private:
    void Read(const std::string& text);

    std::unique_ptr<RelayLink> link_;
    double again_at_ = 0.0;
    double heard_at_ = 0.0;                         // when it last said something, or was asked to
    double patience_ = 5.0;                         // seconds until the next try, longer each time
    bool known_ = false;
    bool asking_ = false;
    int online_ = 0, racing_ = 0;
    std::vector<Race> races_;
};

}  // namespace drag
