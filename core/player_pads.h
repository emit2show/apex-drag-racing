#pragma once

#include <raylib.h>
#include <array>
#include <cstddef>

namespace drag {

// One gamepad with the buttons where the hand finds them, whatever the system calls them. A single Joy-Con held sideways
// is turned here, so that "right" is always the button on the right
struct PadReading {
    bool up = false, down = false, left = false, right = false;   // cross
    bool a = false, b = false, x = false, y = false;              // right, bottom, top and left buttons
    bool l = false, r = false, zl = false, zr = false;
    bool plus = false, minus = false;
    float brake = 0.0f, gas = 0.0f;                               // triggers
    Vector2 stick{0.0f, 0.0f};
    Vector2 right_stick{0.0f, 0.0f};
    bool sideways = false;

    bool Anything() const;        // any button or stick that moves the car of a child
};

// The gamepads that are connected, in order, for the races of two players
class PlayerPads {
public:
    static constexpr int kPlayers = 2;

    int Read();                   // how many there are, up to two
    const PadReading& Pad(int i) const { return pads_[static_cast<size_t>(i)]; }

    // What can be done with the Joy-Con of the Switch: a pair is one controller, or one for each player
    enum class Pairing : int { NONE, WHOLE, HALVES, ON_CONSOLE };
    static Pairing Now();
    static bool Split();
    static bool Join();
    // The controllers go back to how they are for a single player
    static void Leave();

private:
    std::array<PadReading, kPlayers> pads_{};
};

}  // namespace drag
