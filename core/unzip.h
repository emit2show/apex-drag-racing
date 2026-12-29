#pragma once

#include <functional>
#include <string>
#include <vector>

namespace drag {

// Reads the files of a .zip, stored or deflated, one after the other. `take` gets the name, with / between folders, and
// what is inside; it returns false to stop. False when something is damaged, or has a name that leaves the folder
bool Unzip(const std::vector<unsigned char>& zip, const std::function<bool(const std::string&, const std::vector<unsigned char>&)>& take);

}  // namespace drag
