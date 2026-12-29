#pragma once

#include <raylib.h>
#include <string>
#include <vector>

namespace drag {

enum class WindowMode : int { WINDOW = 0, BORDERLESS = 1, FULLSCREEN = 2 };
enum class EffectLevel : int { FEW = 0, SOME = 1, ALL = 2 };

// How the picture is made on this machine. It stays in a file of its own, video.json, because a game that travels
// between the console, the phone and the computer must not take the resolution of one of them to the others
struct VideoSettings {
    WindowMode mode = WindowMode::BORDERLESS;     // computer
    int window_w = 1280, window_h = 720;          // computer: size of the window
    int screen_w = 0, screen_h = 0;               // computer: resolution in full screen, 0 = the one of the monitor
    int samples = 4;                              // computer: smooth edges, 0 = off. Only when the game starts
    bool vsync = true;                            // computer
    int lines = 1080;                             // phone: rows of pixels, 0 = all the ones of the display
    int fps = 60;                                 // 0 = no limit
    EffectLevel effects = EffectLevel::ALL;
    bool show_fps = false;
};

// Everything is drawn as if the screen had 1280 x 720 points. This is where those points become the real pixels.
// A screen that is wider than that shows more at the sides, never less at the top. The pages of the menus stay in the
// middle, between 0 and 1280, with their background from Left() to Left() + Width(). A race starts at 0 and goes to Width()
class Video {
public:
    static constexpr int kPointsW = 1280, kPointsH = 720;
    static Video& Instance();

    void Load();                      // before Open()
    void Save() const;
    bool Open(const char* title);     // InitWindow() as the settings say
    void Apply();                     // after changing the settings
    void ToggleWindow();              // Alt + Enter
    int Fit(bool race);               // before each picture. Returns the width that this page can use
    void Fixed();                     // a plain window of 1280 x 720, for the automatic pictures

    VideoSettings settings;

    static float Left() { return left_; }
    static float Width() { return width_; }
    static Rectangle Across(float y, float height) { return Rectangle{left_, y, width_, height}; }   // from side to side
    // Pixels of the screen for each point of the game
    static float Scale();
    static Vector2 PixelsDrawn();     // of the picture, without the bars at its sides
    std::vector<Vector2> Resolutions() const;     // of the monitor, the largest first
    int MonitorRate() const;
    bool SamplesWait() const { return settings.samples != samples_open_; }    // changed, and only seen the next time

private:
    friend class PageFrame;
    Video() = default;
    static float left_, width_;
    int samples_open_ = 0;
#if !defined(__SWITCH__) && !defined(__ANDROID__)
    WindowMode last_full_ = WindowMode::BORDERLESS;
    int window_open_ = -1;            // what PlaceWindow() was last asked for
    int width_open_ = 0;
    int height_open_ = 0;
#endif
};

// Places are kept as if the screen had 1280 points: the ones at the sides stay by the side, the rest is spread between them
inline constexpr float kSideFrom = 1280.0f / 3.0f, kSideTo = 1280.0f * 2.0f / 3.0f;
inline float Spread(float x, float width) {
    const float more = width - 1280.0f;
    return x <= kSideFrom ? x : (x >= kSideTo ? x + more : kSideFrom + (x - kSideFrom) * (kSideTo - kSideFrom + more) / (kSideTo - kSideFrom));
}
inline float Gather(float x, float width) {
    const float more = width - 1280.0f;
    return x <= kSideFrom ? x : (x >= kSideTo + more ? x - more : kSideFrom + (x - kSideFrom) * (kSideTo - kSideFrom) / (kSideTo - kSideFrom + more));
}
inline Rectangle Spread(Rectangle r, float width) {
    const float mid = r.x + r.width * 0.5f;
    r.x += Spread(mid, width) - mid;
    return r;
}

// For a part of a page that is drawn the other way: from side to side starting at 0, or in the middle between 0 and 1280
class PageFrame {
public:
    explicit PageFrame(bool side_to_side);
    ~PageFrame();
    PageFrame(const PageFrame&) = delete;
    PageFrame& operator=(const PageFrame&) = delete;

private:
    float left_;
};

// Enter as a key of the game: together with Alt it changes the window
inline bool EnterPressed() { return IsKeyPressed(KEY_ENTER) && !IsKeyDown(KEY_LEFT_ALT) && !IsKeyDown(KEY_RIGHT_ALT); }

}  // namespace drag
