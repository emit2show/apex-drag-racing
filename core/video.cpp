#include "video.h"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

#ifdef __ANDROID__
#include <android_native_app_glue.h>
extern "C" struct android_app* GetAndroidApp(void);
#endif

namespace drag {

namespace {

std::string SettingsPath() {
#if defined(__SWITCH__)
    return "sdmc:/switch/drag_racing/video.json";
#elif defined(__ANDROID__)
    const char* folder = GetAndroidApp()->activity->internalDataPath;
    return folder != nullptr ? std::string(folder) + "/video.json" : std::string();
#else
    return "video.json";
#endif
}

int OneOf(int value, std::initializer_list<int> known, int otherwise) {
    return std::find(known.begin(), known.end(), value) != known.end() ? value : otherwise;
}

}  // namespace

float Video::left_ = 0.0f;
float Video::width_ = static_cast<float>(Video::kPointsW);

Video& Video::Instance() {
    static Video video;
    return video;
}

void Video::Load() {
    std::ifstream file(SettingsPath());
    if (!file.is_open()) return;
    const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
    if (!j.is_object()) return;
    const auto number = [&](const char* key, int otherwise) {
        const auto it = j.find(key);
        return it != j.end() && it->is_number_integer() ? it->get<int>() : otherwise;
    };
    const auto flag = [&](const char* key, bool otherwise) {
        const auto it = j.find(key);
        return it != j.end() && it->is_boolean() ? it->get<bool>() : otherwise;
    };
    const VideoSettings usual;
    VideoSettings& s = settings;
    s.mode = static_cast<WindowMode>(std::clamp(number("mode", static_cast<int>(usual.mode)), 0, 2));
    s.window_w = std::clamp(number("window_w", usual.window_w), 640, 7680);
    s.window_h = std::clamp(number("window_h", usual.window_h), 360, 4320);
    s.screen_w = std::clamp(number("screen_w", 0), 0, 7680);
    s.screen_h = std::clamp(number("screen_h", 0), 0, 4320);
    s.samples = OneOf(number("samples", usual.samples), {0, 2, 4, 8}, usual.samples);
    s.vsync = flag("vsync", usual.vsync);
    s.lines = OneOf(number("lines", usual.lines), {0, 720, 1080}, usual.lines);
    s.fps = OneOf(number("fps", usual.fps), {0, 30, 60, 120, 144}, usual.fps);
    s.effects = static_cast<EffectLevel>(std::clamp(number("effects", static_cast<int>(usual.effects)), 0, 2));
    s.show_fps = flag("show_fps", usual.show_fps);
}

void Video::Save() const {
    const VideoSettings& s = settings;
    const nlohmann::json j = {{"mode", static_cast<int>(s.mode)}, {"window_w", s.window_w}, {"window_h", s.window_h}, {"screen_w", s.screen_w}, {"screen_h", s.screen_h},
                              {"samples", s.samples}, {"vsync", s.vsync}, {"lines", s.lines}, {"fps", s.fps}, {"effects", static_cast<int>(s.effects)}, {"show_fps", s.show_fps}};
    std::ofstream file(SettingsPath(), std::ios::trunc);
    file << j.dump(2);
}

void Video::Fixed() {
    settings = VideoSettings{};
    settings.mode = WindowMode::WINDOW;
}

#if defined(__SWITCH__)

// The library of the console draws at its own size, and its driver has no multisampled modes: asking for one makes the
// window fail to open
bool Video::Open(const char* title) {
    SetConfigFlags(FLAG_VSYNC_HINT);
    InitWindow(kPointsW, kPointsH, title);
    if (!IsWindowReady()) return false;
    Apply();
    return true;
}

void Video::Apply() { SetTargetFPS(settings.fps == 30 ? 30 : 60); }
void Video::ToggleWindow() {}
float Video::Scale() { return 1.0f; }
Vector2 Video::PixelsDrawn() { return Vector2{static_cast<float>(kPointsW), static_cast<float>(kPointsH)}; }
std::vector<Vector2> Video::Resolutions() const { return {}; }
int Video::MonitorRate() const { return 60; }
int Video::Fit(bool) { return kPointsW; }
PageFrame::PageFrame(bool) : left_(0.0f) {}
PageFrame::~PageFrame() {}

#else

float Video::Scale() { return GetCanvasInWindow().height / static_cast<float>(kPointsH); }

int Video::Fit(bool race) {
    // Up to two screens side by side
    const float shape = static_cast<float>(GetRenderWidth()) / static_cast<float>(std::max(1, GetRenderHeight()));
    const int width = std::clamp(static_cast<int>(std::lround(shape * static_cast<float>(kPointsH))), kPointsW, kPointsW * 2) / 2 * 2;
    width_ = static_cast<float>(width);
    left_ = race ? 0.0f : static_cast<float>((kPointsW - width) / 2);
    SetCanvasSize(width, kPointsH);
    SetCanvasLeft(left_);
    return race ? width : kPointsW;
}

PageFrame::PageFrame(bool side_to_side) : left_(Video::left_) {
    Video::left_ = side_to_side ? 0.0f : (static_cast<float>(Video::kPointsW) - Video::width_) * 0.5f;
    SetCanvasLeft(Video::left_);
}

PageFrame::~PageFrame() {
    Video::left_ = left_;
    SetCanvasLeft(left_);
}

Vector2 Video::PixelsDrawn() {
    const Rectangle r = GetCanvasInWindow();
    return Vector2{r.width, r.height};
}

#if defined(__ANDROID__)

bool Video::Open(const char* title) {
    SetConfigFlags(FLAG_VSYNC_HINT);
    SetCanvasSize(kPointsW, kPointsH);
    SetDisplayLines(settings.lines);
    InitWindow(kPointsW, kPointsH, title);
    if (!IsWindowReady()) return false;
    Apply();
    return true;
}

void Video::Apply() {
    SetDisplayLines(settings.lines);
    SetDisplayRate(settings.fps == 0 ? 144.0f : static_cast<float>(settings.fps));
    SetTargetFPS(settings.fps);
}

void Video::ToggleWindow() {}
std::vector<Vector2> Video::Resolutions() const { return {}; }
int Video::MonitorRate() const { return 60; }

#else

bool Video::Open(const char* title) {
    unsigned int flags = FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIDDEN;
    if (settings.vsync) flags |= FLAG_VSYNC_HINT;
    if (settings.samples > 0) flags |= FLAG_MSAA_4X_HINT;
    SetCanvasSamples(settings.samples);
    SetConfigFlags(flags);
    InitWindow(kPointsW, kPointsH, title);
    if (!IsWindowReady()) return false;
    samples_open_ = settings.samples;
    SetCanvasSize(kPointsW, kPointsH);
    SetWindowMinSize(640, 360);
    Apply();
    ClearWindowState(FLAG_WINDOW_HIDDEN);
    return true;
}

void Video::Apply() {
    VideoSettings& s = settings;
    if (s.mode != WindowMode::WINDOW) last_full_ = s.mode;
    int w = s.window_w, h = s.window_h;
    if (s.mode == WindowMode::FULLSCREEN) {
        // Another monitor may not know the resolution of the last one
        const std::vector<Vector2> known = Resolutions();
        const bool there = std::any_of(known.begin(), known.end(), [&](const Vector2& r) { return static_cast<int>(r.x) == s.screen_w && static_cast<int>(r.y) == s.screen_h; });
        w = there ? s.screen_w : GetMonitorWidth(GetCurrentMonitor());
        h = there ? s.screen_h : GetMonitorHeight(GetCurrentMonitor());
    } else if (s.mode == WindowMode::BORDERLESS) {
        w = h = 0;
    }
    SetSwapWait(s.vsync);
    // A window that the player stretched by hand stays as it is until something about it is chosen
    if (window_open_ != static_cast<int>(s.mode) || width_open_ != w || height_open_ != h) {
        PlaceWindow(static_cast<int>(s.mode), w, h);
        window_open_ = static_cast<int>(s.mode);
        width_open_ = w;
        height_open_ = h;
    }
    SetTargetFPS(s.fps);
}

void Video::ToggleWindow() {
    settings.mode = settings.mode == WindowMode::WINDOW ? last_full_ : WindowMode::WINDOW;
    Apply();
    Save();
}

std::vector<Vector2> Video::Resolutions() const {
    std::vector<Vector2> out(40);
    out.resize(static_cast<size_t>(GetMonitorSizes(out.data(), static_cast<int>(out.size()))));
    return out;
}

int Video::MonitorRate() const {
    const int rate = GetMonitorRefreshRate(GetCurrentMonitor());
    return rate > 0 ? rate : 60;      // some do not tell
}

#endif
#endif

}  // namespace drag
