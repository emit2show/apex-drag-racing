#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#ifdef _WIN32
#include <thread>
#endif

namespace drag {

enum class UpdatePhase {
    IDLE,
    CHECKING,
    UP_TO_DATE,
    AVAILABLE,
    DOWNLOADING,
    READY,   // new build downloaded: the console and the computer swap it when the game closes, Android asks the player
    FAILED
};

struct UpdateStatus {
    UpdatePhase phase = UpdatePhase::IDLE;
    std::string latest;    // tag of the newest GitHub release
    std::string notes;     // first lines of its description
    std::string message;   // what went wrong, when phase is FAILED, or why a download is waiting
    int64_t bytes_done = 0;
    int64_t bytes_total = 0;
};

// Looks for new GitHub releases and installs them.
// - Switch: downloads drag_racing.nro in the background, swaps it once the game closes and relaunches it
// - Android: downloads drag_racing.apk with the download manager of the system and hands it to the installer.
//   Android only accepts it when both builds were signed with the same key (see .github/workflows/release.yml)
// - Windows: downloads drag_racing.zip in the background, changes the files of the game once it closes and opens it again
class OtaUpdater {
public:
    static constexpr const char* kAppVersion = "V1.2.2";
    static constexpr const char* kDefaultRepo = "emit2show/apex-drag-racing";

    static OtaUpdater& Instance();

    void SetExecutablePath(const char* argv0);
    // Call after InitWindow(): on Android there are no files to read before that
    void LoadConfig();
    const std::string& Repo() const { return repo_; }
    UpdateStatus Status() const;

    // A silent check never reports failures (used when the game starts)
    void StartCheck(bool silent);
    void StartDownload();
    // Installs a build that is READY. Returns true when the game has to close for that
    bool Install();
#ifdef __ANDROID__
    // Follows the download. Call once per frame from the main thread
    void PollDownload();
#endif

    // Stops any background work. Call before closing the network.
    void Finish();
    // Puts the downloaded build in place. Call after romfsExit(): the running .nro is locked until then.
    void ApplyPendingUpdate();

private:
    OtaUpdater() = default;

    bool HttpGet(const std::string& url,
                 const std::string& accept_header,
                 std::string& out_body,
                 int& out_http_code,
                 std::string& out_err) const;
    void RunCheck(bool silent);
    void RunDownload();
    void Fail(const std::string& message, bool silent);
    bool Busy() const;
#ifdef __SWITCH__
    static void CheckThread(void* silent);
    static void DownloadThread(void* self);
    void Launch(void (*entry)(void*), void* arg);
    bool relaunch_ = false;
#endif
#ifdef _WIN32
    std::thread worker_;
    bool relaunch_ = false;
#endif
#ifdef __ANDROID__
    int64_t download_id_ = -1;
    double next_poll_ = 0.0;
#endif

    mutable std::mutex mutex_;
    UpdateStatus status_;
    std::string asset_url_;
    std::string asset_sha256_;

    std::string exec_path_;
    std::string repo_ = kDefaultRepo;
    std::string github_token_;
    std::atomic<bool> cancel_{false};
};

}  // namespace drag
