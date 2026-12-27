#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>

namespace drag {

enum class UpdatePhase {
    IDLE,
    CHECKING,
    UP_TO_DATE,
    AVAILABLE,
    DOWNLOADING,
    READY,   // new build verified on the SD card, waiting for the game to close
    FAILED
};

struct UpdateStatus {
    UpdatePhase phase = UpdatePhase::IDLE;
    std::string latest;    // tag of the newest GitHub release
    std::string notes;     // first lines of its description
    std::string message;   // what went wrong, when phase is FAILED
    int64_t bytes_done = 0;
    int64_t bytes_total = 0;
};

// Looks for new GitHub releases and installs them.
// - Switch: downloads drag_racing.nro in the background, swaps it once the game closes and relaunches it
// - Android: opens the .apk of the new release in the browser
class OtaUpdater {
public:
    static constexpr const char* kAppVersion = "V0.3.1";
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
    void RequestRelaunch() { relaunch_ = true; }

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
#endif

    mutable std::mutex mutex_;
    UpdateStatus status_;
    std::string asset_url_;
    std::string asset_sha256_;

    std::string exec_path_;
    std::string repo_ = kDefaultRepo;
    std::string github_token_;
    std::atomic<bool> cancel_{false};
    bool relaunch_ = false;
};

}  // namespace drag
