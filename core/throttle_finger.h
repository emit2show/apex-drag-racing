#pragma once

#include <raylib.h>

#include <algorithm>
#include <vector>

namespace drag {

// The thumb on the throttle of a touch screen. Once it has pressed it, the throttle stays open wherever the thumb goes, until it is
// lifted: a slide to the left changes up, a slide up opens the nitro. The slide is measured from where the thumb was a moment ago,
// so it works with the buttons in any place, and a thumb that creeps along the glass does nothing
class ThrottleFinger {
public:
    struct Move {
        bool gas = false;           // this finger drives: what is under it now does not count
        bool shift_up = false;      // only in the picture where the slide gets there
        bool shifting = false;      // since then, until it comes back
        bool nitro = false;
    };

    // Before the fingers of a new picture
    void Begin() {
        for (Finger& f : fingers_) f.seen = false;
    }
    Move Follow(int id, Vector2 at, bool on_throttle, float dt) {
        auto it = std::find_if(fingers_.begin(), fingers_.end(), [id](const Finger& f) { return f.id == id; });
        if (it == fingers_.end()) {
            if (!on_throttle) return {};
            fingers_.push_back(Finger{id, at, at});
            it = fingers_.end() - 1;
        }
        Finger& f = *it;
        f.seen = true;
        const float creep = std::min(1.0f, dt / kForgetSec);
        const float left = f.rest.x - at.x, up = f.rest.y - at.y;
        Move m;
        m.gas = true;
        if (f.shifting) {
            f.rest.x = std::min(f.rest.x, at.x);
            f.shifting = at.x - f.rest.x < kBack;
        } else if (left >= kSlide && left > up) {
            f.shifting = m.shift_up = true;
            f.home = f.rest;
            f.rest = at;
        }
        if (f.nitro) {
            f.rest.y = std::min(f.rest.y, at.y);
            f.nitro = at.y - f.rest.y < kBack;
        } else if (up >= kSlide && up > left) {
            f.nitro = true;
            f.home = f.rest;
            f.rest = at;
        }
        // On the way back it is followed at once, up to where the slide began: another one may come right after
        const auto settle = [creep](float rest, float home, float now) { return std::max(rest + (now - rest) * creep, std::min(now, home)); };
        if (!f.shifting) f.rest.x = settle(f.rest.x, f.home.x, at.x);
        if (!f.nitro) f.rest.y = settle(f.rest.y, f.home.y, at.y);
        m.shifting = f.shifting;
        m.nitro = f.nitro;
        return m;
    }
    // The ones that were lifted
    void End() {
        fingers_.erase(std::remove_if(fingers_.begin(), fingers_.end(), [](const Finger& f) { return !f.seen; }), fingers_.end());
    }

private:
    static constexpr float kSlide = 52.0f;       // of the 720 points of the height of the screen: about 5 mm on a phone
    static constexpr float kBack = 24.0f;        // to be ready for another one
    static constexpr float kForgetSec = 0.7f;

    struct Finger {
        int id = 0;
        Vector2 rest{0.0f, 0.0f};
        Vector2 home{0.0f, 0.0f};
        bool shifting = false;
        bool nitro = false;
        bool seen = true;
    };
    std::vector<Finger> fingers_;
};

}  // namespace drag
