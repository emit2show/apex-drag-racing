#include "race_list.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>

namespace drag {

namespace {

constexpr double kFirstPatience = 5.0;
constexpr double kMostPatience = 60.0;
// A line may die without a word, with a phone in a pocket: silence for this long and it is asked again
constexpr double kStaleOnScreen = 25.0;
constexpr double kStale = 240.0;
constexpr size_t kMostRaces = 40;

double Clock() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

}  // namespace

void RaceList::Stop() {
    link_.reset();
    known_ = asking_ = false;
    online_ = racing_ = 0;
    races_.clear();
}

void RaceList::Refresh() {
    if (asking_) return;
    link_.reset();
    patience_ = kFirstPatience;
    again_at_ = 0.0;
    asking_ = true;
    heard_at_ = Clock();
}

void RaceList::Update(const std::string& server, bool looking) {
    if (server.empty() || !RelayLink::Possible()) return;
    const double now = Clock();
    if (known_ && now - heard_at_ > (looking ? kStaleOnScreen : kStale)) {
        asking_ = false;
        Refresh();
    }
    if (link_ == nullptr) {
        if (now < again_at_) return;
        link_ = std::make_unique<RelayLink>(server, "/lista");
    }
    std::string text;
    while (link_->Next(text)) Read(text);
    if (link_->Now() != RelayLink::State::CLOSED) return;
    if (known_) patience_ = kFirstPatience;
    Stop();
    again_at_ = now + patience_;
    patience_ = std::min(patience_ * 2.0, kMostPatience);
}

void RaceList::Read(const std::string& text) {
    const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
    if (!j.is_object()) return;
    const auto number = [&j](const char* key) {
        const auto it = j.find(key);
        return it != j.end() && it->is_number_integer() ? std::clamp(it->get<int>(), 0, 99999) : 0;
    };
    known_ = true;
    asking_ = false;
    heard_at_ = Clock();
    online_ = std::max(1, number("online"));
    racing_ = number("racing");
    races_.clear();
    const auto list = j.find("races");
    if (list == j.end() || !list->is_array()) return;
    for (const nlohmann::json& r : *list) {
        if (!r.is_object() || races_.size() == kMostRaces) continue;
        const auto said = [&r](const char* key) {
            const auto it = r.find(key);
            return it != r.end() && it->is_string() ? it->get<std::string>().substr(0, 60) : std::string();
        };
        races_.push_back({said("code"), said("name"), said("device"), said("car"), said("grade"), said("version")});
    }
}

}  // namespace drag
