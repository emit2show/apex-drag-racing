#pragma once

namespace drag {

// Nintendo Switch only: keeps what the game did in sdmc:/switch/drag_racing/log.txt, crashes included,
// so a failure on the console can be explained afterwards. Does nothing on the other platforms.
void OpenCrashLog(const char* version);

}  // namespace drag
