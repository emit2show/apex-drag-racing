#pragma once

#include <cstdint>
#include <functional>

namespace drag {

// Work that waits for the network, away from the game. False when the system has no room for another thread.
// Never std::thread::detach(): the Switch does not have it, and asking for it closes the game
bool InBackground(std::function<void()> work);
void TidyBackground();      // at the end of the game, when all the work is known to be over

uint32_t AnyNumber();       // nobody can guess it. std::random_device is not to be trusted on the Switch

}  // namespace drag
