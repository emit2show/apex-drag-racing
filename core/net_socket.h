#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace drag::net {

// The few things of the network that change from one system to another. A socket travels as a plain number, below 0 = none,
// so that nobody else has to include the headers of the system. Nothing here waits
bool Open();                                  // false when there is no network at all
uint32_t OwnAddress();                        // in the house, as a number that reads from left to right. 0 = not connected
intptr_t Listen(uint16_t port);
intptr_t Accept(intptr_t listener);
intptr_t Connect(uint32_t address, uint16_t port);
int Connected(intptr_t s);                    // 0 = still trying, 1 = connected, -1 = nobody there
void Close(intptr_t& s);
bool SendSome(intptr_t s, std::string& out);  // as much as the network takes now, taken out of the front. False when it broke
bool ReadSome(intptr_t s, std::string& in);

}  // namespace drag::net
