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

    // The page of the console that says who holds what, where a pair of Joy-Con can be split in two
    static constexpr bool CanPair() {
#ifdef __SWITCH__
        return true;
#else
        return false;
#endif
    }
    static bool Pair();
    // Two halves of the same pair become one gamepad again
    static void Join();

private:
    std::array<PadReading, kPlayers> pads_{};
};

}  // namespace drag
