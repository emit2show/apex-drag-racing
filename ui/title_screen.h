#pragma once

#include "../core/input_manager.h"

#include <raylib.h>

namespace drag {

// What is seen when the game opens: a painting of the strip that is alive, the name of the game, and a line that asks for
// any button. It holds its pictures only while it is on the screen
class TitleScreen {
public:
    ~TitleScreen() { Close(); }
    void Open() { open_ = true; }
    void Leave() { open_ = false; }
    void Close();       // gives the pictures back, once the last one with them has been shown
    bool IsOpen() const { return open_; }
    // From side to side. Returns true when somebody presses something
    bool Draw(const InputState& in, float dt);

private:
    bool open_ = false;
    bool tried_ = false;
    float shown_sec_ = 0.0f;
    Texture2D scene_{}, logo_{};
};

}  // namespace drag
