#pragma once

#include <raylib.h>
#include <string>

namespace drag {

// Keeps a picture where the player can find it: the gallery of the phone, the SD card or the folder of the game.
// Returns what to tell the player, and whether it worked
std::string StorePhoto(const Image& image, bool& ok);

}  // namespace drag
