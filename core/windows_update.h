#pragma once

#ifdef _WIN32

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// How the game changes itself on Windows. The package is unpacked beside the game, in a folder that nobody else uses, and
// its files only take the places of the old ones when all of them are there. What the player keeps in the folder of the
// game (saves, photographs, settings) is never in the package, so it is never touched
namespace drag::win {

// Reads an https address, following it wherever it goes. `take` gets each piece and the size of the whole, 0 = not told,
// and returns false to stop. Returns the answer of the server, 0 = no connection
int Get(const std::string& url, const std::vector<std::string>& headers, const std::atomic<bool>& cancel, const std::function<bool(const char*, size_t, int64_t)>& take);

// Downloads, checks and unpacks a version. Returns what went wrong, in the words of the player, empty = nothing
std::string Fetch(const std::string& url, const std::vector<std::string>& headers, int64_t size, const std::string& sha256, const std::atomic<bool>& cancel, const std::function<void(int64_t)>& progress);

// Puts the unpacked version in place, or leaves everything as it was
bool Swap();
void Relaunch();
void TidyUp();

}  // namespace drag::win

#endif
