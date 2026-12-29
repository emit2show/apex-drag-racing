#pragma once

#include "../render/car_renderer.h"
#include "../render/track_renderer.h"

#include <array>

namespace drag {

// Two cars nose to nose in the workshop. At first the door is open and all the light comes from outside, behind them: only
// their shapes can be seen. Then the door comes down, the lamps go on and there they are
class FaceOff {
public:
    ~FaceOff() { Unload(); }
    void Unload();
    // `reveal`: 0 = the door is open, 1 = everything is in sight. `theirs` may be missing
    void Draw(const GameDatabase& db, CarRenderer& cars, const OwnedCar& mine, const OwnedCar* theirs, const Rectangle& view, float reveal, float time);

private:
    void Paint(const GameDatabase& db, CarRenderer& cars, const OwnedCar& car, float ppm, RenderTexture2D& on) const;
    float scale_ = 1.0f;     // pixels of those pictures for each point of the screen
    bool tried_ = false;
    Texture2D open_{}, closed_{};
    Shader shape_{};
    std::array<RenderTexture2D, 2> pictures_{};
};

}  // namespace drag
