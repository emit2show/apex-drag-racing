#pragma once

#include <chrono>
#include <cstdint>
#include <string>

namespace drag {

// Hands a saved game from one device to another over the network of the house, without servers or accounts.
// One of them shows a code, that says where it is and proves that whoever calls can see its screen. Then both show each
// other their game and the player decides, on either of them, which one stays. Nothing here blocks: call Update() every frame.
class SaveSync {
public:
    enum class Phase { IDLE, WAITING, CONNECTING, TRADING, CHOOSING, DONE, FAILED };

    static constexpr int kCodeDigits = 8;

    SaveSync() = default;
    ~SaveSync() { Stop(); }
    SaveSync(const SaveSync&) = delete;
    SaveSync& operator=(const SaveSync&) = delete;

    // `game` is what the other side gets to see and may keep. Both need the same version, or cars could be lost on the way
    void Host(const std::string& game, const std::string& version, const std::string& device);
    void Join(const std::string& code, const std::string& game, const std::string& version, const std::string& device);
    void Update();
    void Choose(bool keep_mine);
    void Stop();

    Phase Now() const { return phase_; }
    const std::string& Code() const { return code_; }
    const std::string& Problem() const { return problem_; }
    const std::string& OtherDevice() const { return other_device_; }
    const std::string& OtherGame() const { return other_game_; }
    bool KeptMine() const { return kept_mine_; }  // once DONE

private:
    enum Kind : uint8_t { HELLO = 1, REFUSED, GAME, CHOICE, DECISION, ALIVE };

    void Fail(const std::string& why);
    void Send(Kind kind, const std::string& body);
    void Accept();
    bool Move();                       // sends and receives what fits, false when the other side is gone
    void Handle(Kind kind, const std::string& body);
    void Decide(bool host_stays);
    void CloseLink();
    std::string Greeting() const;

    Phase phase_ = Phase::IDLE;
    bool hosting_ = false;
    bool kept_mine_ = false;
    bool greeted_ = false;
    bool connected_ = false;
    int wrong_codes_ = 0;
    intptr_t listener_ = -1;
    intptr_t link_ = -1;
    std::string code_, game_, version_, device_;
    std::string other_device_, other_game_, problem_;
    std::string out_, in_;
    std::chrono::steady_clock::time_point heard_{}, spoke_{};
};

}  // namespace drag
