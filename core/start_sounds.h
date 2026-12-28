#pragma once

#include <string>
#include <vector>

namespace drag {

// Recordings of engines being started, cut in pieces: the starter coming in, a turn that can go on for as long as it takes,
// and what follows from the moment the engine catches. All of them are in one strip of samples
struct StartRecording {
    std::string id;
    bool diesel = false;
    float beat_hz = 8.0f;        // compressions per second
    int from = 0, loop_from = 0, loop_to = 0, caught = 0, to = 0;
};
struct StartSounds {
    std::vector<float> samples;
    float rate = 32000.0f;
    std::vector<StartRecording> list;
};

}  // namespace drag
