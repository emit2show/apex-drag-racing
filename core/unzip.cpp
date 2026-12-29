#include "unzip.h"

#include <raylib.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>

// The decompressor that comes inside raylib
extern "C" int sinflate(void* out, int cap, const void* in, int size);

namespace drag {

namespace {

uint32_t Read(const std::vector<unsigned char>& b, size_t at, int bytes) {
    uint32_t v = 0;
    for (int i = 0; i < bytes; ++i) v |= static_cast<uint32_t>(b[at + static_cast<size_t>(i)]) << (8 * i);
    return v;
}

bool SafeName(const std::string& name) {
    if (name.empty() || name[0] == '/' || name.find_first_of("\\:*?\"<>|") != std::string::npos) return false;
    for (size_t at = 0; at <= name.size();) {
        const size_t end = std::min(name.find('/', at), name.size());
        const std::string part = name.substr(at, end - at);
        if (part == ".." || part == ".") return false;
        at = end + 1;
    }
    return true;
}

}  // namespace

bool Unzip(const std::vector<unsigned char>& zip, const std::function<bool(const std::string&, const std::vector<unsigned char>&)>& take) {
    constexpr size_t kEnd = 22, kEntry = 46, kLocal = 30;
    constexpr uint32_t kLargest = 512u * 1024u * 1024u;
    if (zip.size() < kEnd) return false;
    // The list of files is at the end, before a comment of any size
    size_t end = zip.size() - kEnd;
    while (Read(zip, end, 4) != 0x06054b50u) {
        if (end == 0 || zip.size() - end > 65557) return false;
        --end;
    }
    const uint32_t count = Read(zip, end + 10, 2);
    size_t at = Read(zip, end + 16, 4);
    std::vector<unsigned char> out;
    for (uint32_t i = 0; i < count; ++i) {
        if (at + kEntry > zip.size() || Read(zip, at, 4) != 0x02014b50u) return false;
        const uint32_t flags = Read(zip, at + 8, 2), method = Read(zip, at + 10, 2), crc = Read(zip, at + 16, 4);
        const uint32_t packed = Read(zip, at + 20, 4), size = Read(zip, at + 24, 4);
        const uint32_t name_size = Read(zip, at + 28, 2), extra = Read(zip, at + 30, 2), comment = Read(zip, at + 32, 2);
        const size_t local = Read(zip, at + 42, 4);
        if (at + kEntry + name_size > zip.size()) return false;
        const std::string name(reinterpret_cast<const char*>(zip.data() + at + kEntry), name_size);
        at += kEntry + name_size + extra + comment;
        if (!SafeName(name)) return false;
        if (name.back() == '/') continue;
        if ((flags & 1u) != 0 || size > kLargest || local + kLocal > zip.size() || Read(zip, local, 4) != 0x04034b50u) return false;
        const size_t from = local + kLocal + Read(zip, local + 26, 2) + Read(zip, local + 28, 2);
        if (from + packed > zip.size()) return false;
        if (method == 0) {
            if (packed != size) return false;
            out.assign(zip.begin() + static_cast<std::ptrdiff_t>(from), zip.begin() + static_cast<std::ptrdiff_t>(from + size));
        } else if (method == 8) {
            out.resize(static_cast<size_t>(size) + 64);
            if (sinflate(out.data(), static_cast<int>(out.size()), zip.data() + from, static_cast<int>(packed)) != static_cast<int>(size)) return false;
            out.resize(size);
        } else {
            return false;
        }
        if (size > 0 && ComputeCRC32(out.data(), static_cast<int>(size)) != crc) return false;
        if (!take(name, out)) return false;
    }
    return count > 0;
}

}  // namespace drag
