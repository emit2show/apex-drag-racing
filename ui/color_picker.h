#pragma once

#include "../audio/engine_synth.h"
#include "../core/game_db.h"
#include "../core/input_manager.h"
#include <raylib.h>
#include <string>

namespace drag {

// Window to choose a colour: ready-made ones first, RGB or hue sliders for who wants an exact tone.
// The colour changes live; A keeps it and B brings the old one back.
class ColorPicker {
public:
    void Open(const std::string& title, RGBAColor current, bool with_opacity);
    void Close() { open_ = false; }
    bool IsOpen() const { return open_; }
    void Draw(const GameDatabase& db, const InputState& in, EngineAudioSynth& audio, Rectangle panel, RGBAColor& color);

private:
    enum class Page : int { PALETTE = 0, RGB = 1, HSV = 2 };

    void SyncHsv(RGBAColor c);

    bool open_ = false;
    bool fresh_ = false;
    bool with_opacity_ = false;
    std::string title_;
    RGBAColor before_{};
    Page page_ = Page::PALETTE;
    int cursor_ = 0;
    int row_ = 0;
    // Kept apart from the 8-bit colour, which is too coarse to read hue and saturation back from dark tones
    Vector3 hsv_{0.0f, 0.0f, 0.0f};
    RGBAColor hsv_rgb_{};
};

// Row with the current colour that opens a picker
bool DrawColorRow(Rectangle row, const char* label, const std::string& value, RGBAColor color, bool selected);

// Name of a ready-made colour, or its RGB values
std::string ColorName(const GameDatabase& db, RGBAColor c);

}  // namespace drag
