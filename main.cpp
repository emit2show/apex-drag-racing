#include "core/app.h"
#include "core/crash_log.h"
#include "core/ota_updater.h"
#include <cstring>

#ifdef __SWITCH__
#include <curl/curl.h>
#include <switch.h>
#endif

namespace {

void OpenSystemServices() {
#ifdef __SWITCH__
    romfsInit();
    // Wider TCP windows than the default: the console downloads new versions much faster
    SocketInitConfig cfg = *socketGetDefaultInitConfig();
    cfg.tcp_rx_buf_size = 0x40000;
    cfg.tcp_rx_buf_max_size = 0x100000;
    cfg.sb_efficiency = 8;
    if (R_FAILED(socketInitialize(&cfg))) socketInitializeDefault();
    curl_global_init(CURL_GLOBAL_DEFAULT);
#endif
}

void CloseSystemServices() {
    drag::OtaUpdater::Instance().Finish();
#ifdef __SWITCH__
    curl_global_cleanup();
    socketExit();
    romfsExit();
#endif
    drag::OtaUpdater::Instance().ApplyPendingUpdate();
}

}  // namespace

int main(int argc, char** argv) {
    drag::OpenCrashLog(drag::OtaUpdater::kAppVersion);
    OpenSystemServices();
    if (argc > 0 && argv != nullptr) {
        drag::OtaUpdater::Instance().SetExecutablePath(argv[0]);
    }

    drag::DragRacingApp app;

    const char* screenshots_dir = nullptr;
    const char* screenshots_from = "";
    const char* scenery_dir = nullptr;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--validate") == 0) {
            int rc = app.RunHeadlessValidation();
            CloseSystemServices();
            return rc;
        }
        if (std::strcmp(argv[i], "--screenshots") == 0 && i + 1 < argc) {
            screenshots_dir = argv[++i];
            if (i + 1 < argc && argv[i + 1][0] != '-') screenshots_from = argv[++i];
        }
        if (std::strcmp(argv[i], "--cenarios") == 0 && i + 1 < argc) {
            scenery_dir = argv[++i];
        }
    }

    if (app.Initialize(screenshots_dir != nullptr || scenery_dir != nullptr)) {
        if (screenshots_dir != nullptr) {
            int rc = app.RunScreenshotTour(screenshots_dir, screenshots_from);
            app.Shutdown();
            CloseSystemServices();
            return rc;
        }
        if (scenery_dir != nullptr) {
            int rc = app.RunSceneryShots(scenery_dir);
            app.Shutdown();
            CloseSystemServices();
            return rc;
        }
        app.Run();
        app.Shutdown();
    }

    CloseSystemServices();
    return 0;
}
