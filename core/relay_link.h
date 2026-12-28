#pragma once

#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <string>

namespace drag {

// A way to whoever is behind another router: both sides call the same small server (see server/), that hands to one what
// the other one says. It is a WebSocket over TLS. The waiting happens in two threads, so no call from the game ever blocks
class RelayLink {
public:
    enum class State { CONNECTING, OPEN, CLOSED };

    // `server` is a name such as "sala.example.dev". "ws://name:port" goes without TLS, for tests at home
    RelayLink(const std::string& server, const std::string& path);
    ~RelayLink();
    RelayLink(const RelayLink&) = delete;
    RelayLink& operator=(const RelayLink&) = delete;

    State Now() const { return shared_->state.load(); }
    int Answer() const { return shared_->answer.load(); }  // what the server said to the call: 101 = come in, 404 = no such room, 0 = nothing
    void Send(const std::string& message);
    bool Next(std::string& message);               // false when there is nothing new
    static bool Possible();                        // this system knows how to call the server
    static void WaitForAll();                      // at the end of the game: no thread may outlive it

    // One system each: the connection itself. Receive() waits; the others may be called meanwhile from another thread
    class Pipe {
    public:
        virtual ~Pipe() = default;
        virtual int Open(const std::string& server, const std::string& path) = 0;  // the answer of the server
        virtual bool Send(const std::string& message) = 0;
        virtual bool KeepAlive() = 0;
        virtual bool Receive(std::string& message) = 0;    // false when it is over
        virtual void Shut() = 0;                           // wakes up whoever is waiting
    };

private:
    // What the threads need outlives the link: closing a connection that never answered may take a while
    struct Shared {
        std::unique_ptr<Pipe> pipe;
        std::mutex mutex;
        std::condition_variable wake;
        std::deque<std::string> out, in;
        std::atomic<bool> stop{false};
        bool written = false;                              // the thread that sends is over
        std::atomic<State> state{State::CONNECTING};
        std::atomic<int> answer{0};
    };
    static void Talk(const std::shared_ptr<Shared>& s, const std::string& server, const std::string& path);
    static void Write(Shared& s);
    static std::unique_ptr<Pipe> MakePipe();

    std::shared_ptr<Shared> shared_;
};

}  // namespace drag
