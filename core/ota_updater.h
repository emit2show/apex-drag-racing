#pragma once

#include "game_db.h"
#include <string>

namespace drag {

class OtaUpdater {
public:
    static constexpr const char* kAppVersion = "v2.0.0";
    static constexpr const char* kDefaultRepo = "emit2show/apex-drag-racing";
    static constexpr const char* kDefaultBranch = "main";

    static OtaUpdater& Instance();

    void SetExecutablePath(const char* argv0);
    void LoadConfig();
    bool SaveConfig() const;

    const std::string& Repo() const { return repo_; }
    const std::string& Branch() const { return branch_; }
    bool HasToken() const { return !github_token_.empty(); }
    std::string MaskedToken() const;

    bool PasteTokenFromClipboard(std::string& out_msg);
    void ClearToken();

    // Hot-updates data/*.json from GitHub branch and reloads GameDatabase in-place (Switch, Android & PC)
    bool SyncJsonDatabase(GameDatabase& db, std::string& out_msg);

    // Checks GitHub Releases (latest):
    // - On Switch: downloads drag_racing.nro directly to SD card and replaces current .nro
    // - On Android: checks latest release and opens drag_racing.apk download/install in Android browser
    bool CheckAndUpdateAppBinary(std::string& out_msg);

private:
    OtaUpdater() = default;

    bool HttpGet(const std::string& url,
                 const std::string& accept_header,
                 std::string& out_body,
                 int& out_http_code,
                 std::string& out_err) const;

    std::string exec_path_;
    std::string repo_ = kDefaultRepo;
    std::string branch_ = kDefaultBranch;
    std::string github_token_;
    bool config_loaded_ = false;
};

}  // namespace drag
