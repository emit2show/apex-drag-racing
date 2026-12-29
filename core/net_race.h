#pragma once

#include "relay_link.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace drag {

// Two people racing from two devices. One opens the race and gets a code of eight digits; the other types it. The code leads
// both to the same place in two ways at once: straight to the device, when they share a Wi-Fi, or to a room of the server,
// from anywhere. Whichever answers first stays. Each device runs its own car and tells the other where it is.
// Nothing here blocks: call Update() every frame.
class NetRace {
public:
    enum class Phase { IDLE, WAITING, CONNECTING, LOBBY, FAILED };
    static constexpr int kCodeDigits = 8;

    struct Person {
        std::string name;
        std::string device;
    };
    // What the one that opened the race chooses for both
    struct Rules {
        int distance = 0;
        uint32_t day = 1;
    };

    NetRace() = default;
    ~NetRace() { Stop(); }
    NetRace(const NetRace&) = delete;
    NetRace& operator=(const NetRace&) = delete;

    // What the list of open races says about one of them
    struct Card {
        std::string car;
        std::string grade;
    };

    // `server`: where the rooms are, empty = only the network of the house. With a card anybody sees the race and may enter
    void Host(const std::string& server, const std::string& version, const Person& me, const Card* card = nullptr);
    void Join(const std::string& code, const std::string& server, const std::string& version, const Person& me);
    void Update();
    void Stop();                                      // says goodbye first

    Phase Now() const { return phase_; }
    bool Hosting() const { return hosting_; }
    bool Announced() const { return !card_.empty(); }  // in the list, and not only for whoever has the code
    const std::string& Code() const { return code_; }
    const std::string& Problem() const { return problem_; }
    const Person& Other() const { return other_; }
    bool FarAway() const { return through_server_; }  // through the server and not the Wi-Fi
    bool ServerReady() const { return server_ready_; }  // while waiting: somebody from another house can already come in
    float PingMs() const { return best_round_ * 500.0f; }  // one way

    // ---- The lobby ----
    void ShowCar(const std::string& car);             // told again only when it changes
    void ShowRules(const Rules& rules);               // the host
    void SetReady(bool ready);
    const std::string& OtherCar() const { return other_car_; }
    int OtherCarNumber() const { return other_car_number_; }  // changes with each car that arrives
    const Rules& Chosen() const { return rules_; }
    bool Ready() const { return ready_; }
    bool OtherReady() const { return other_ready_; }

    // ---- The race ----
    void Start();                                     // the host, with both ready
    int RaceNumber() const { return race_; }          // a new one = go to the track
    void SayStaged();
    // Seconds until the tree starts, the same instant on both sides. False while somebody is not at the line
    bool TreeIn(float& seconds) const;
    void SayWhere(const std::string& news);           // of our own car
    bool HearWhere(std::string& news);                // the last thing that was heard of the other
    void LeaveRace();                                 // back to the lobby in the middle of it
    bool OtherLeftRace() const { return other_left_race_; }
    // After a false start: both go back to the line, or whoever made it gives the race up
    void Retry();
    bool HearRetry();                                 // the other one asked for it
    void SayOut();
    bool OtherIsOut() const { return other_out_; }

    // Online 2.0: Quick Reactions & Garage Respect
    void SendReaction(int id);
    bool HearReaction(int& out_id);
    void SendRespect();
    bool HearRespect();

private:
    enum Kind : uint8_t { HELLO = 1, REFUSED, BYE, PING, PONG, CAR, RULES, READY, GO, STAGED, TREE, WHERE, LEFT, REACT, RESPECT, RETRY, OUT };

    // One of the ways to the other side
    struct Line {
        std::unique_ptr<RelayLink> relay;
        intptr_t socket = -1;
        bool open = false;
        bool dead = false;
        std::string in, out;
        double since = 0.0;
        ~Line();
        void Send(const std::string& message);
        void Move(double now, std::vector<std::string>& arrived);
    };

    void Fail(const std::string& why);
    void Forget();
    void BackToLine(int attempt);
    void Say(Kind kind, const std::string& body);
    static std::string Message(Kind kind, const std::string& body);
    void Hear(size_t line, const std::string& message);
    void Greet(size_t line, const std::string& body);
    void OpenRoom();
    void OpenWithNewCode();
    std::string Greeting() const;
    static double Clock();

    Phase phase_ = Phase::IDLE;
    bool hosting_ = false;
    bool through_server_ = false;
    bool server_ready_ = false;
    int wrong_codes_ = 0;
    std::string server_, version_, code_, problem_, refusal_;
    std::string card_;                                // as it goes in the call to the server
    Person me_, other_;
    intptr_t listener_ = -1;
    uint32_t address_ = 0;
    std::vector<std::unique_ptr<Line>> lines_;        // once in the lobby, only one
    double room_again_ = 0.0;

    double heard_ = 0.0, pinged_ = 0.0;
    float best_round_ = 0.1f;                         // there and back, seconds
    double round_age_ = 0.0;
    double ahead_ = 0.0;                              // their clock minus ours

    std::string my_car_, other_car_, where_;
    int other_car_number_ = 0;
    Rules rules_;
    bool ready_ = false, other_ready_ = false;
    int race_ = 0;
    bool staged_ = false, other_staged_ = false, other_left_race_ = false;
    bool where_new_ = false;
    int attempt_ = 0;                                 // goes up each time the same race starts again
    bool retry_new_ = false, other_out_ = false;
    double tree_at_ = -1.0;                           // by our clock, below 0 = not yet
    int other_react_ = -1;
    bool other_respect_ = false;
};

}  // namespace drag
