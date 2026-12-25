#include "core/app.h"
#include "core/ota_updater.h"
#include <cstring>

#ifdef __SWITCH__
#include <switch.h>
#endif

int main(int argc, char** argv) {
#ifdef __SWITCH__
    romfsInit();
    socketInitializeDefault();
#endif
    if (argc > 0 && argv != nullptr) {
        drag::OtaUpdater::Instance().SetExecutablePath(argv[0]);
    }

    drag::DragRacingApp app;

    const char* screenshots_dir = nullptr;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--validate") == 0) {
            int rc = app.RunHeadlessValidation();
#ifdef __SWITCH__
            socketExit();
            romfsExit();
#endif
            return rc;
        }
        if (std::strcmp(argv[i], "--screenshots") == 0 && i + 1 < argc) {
            screenshots_dir = argv[++i];
        }
    }

    if (app.Initialize()) {
        if (screenshots_dir != nullptr) {
            int rc = app.RunScreenshotTour(screenshots_dir);
            app.Shutdown();
#ifdef __SWITCH__
            socketExit();
            romfsExit();
#endif
            return rc;
        }
        app.Run();
        app.Shutdown();
    }

#ifdef __SWITCH__
    socketExit();
    romfsExit();
#endif
    return 0;
}
