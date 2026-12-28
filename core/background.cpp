#include "background.h"

#include <utility>

#ifdef __SWITCH__
#include <switch.h>
#include <atomic>
#include <list>
#include <mutex>
#else
#include <random>
#include <thread>
#endif

namespace drag {

#ifdef __SWITCH__

namespace {

constexpr size_t kStackBytes = 256 * 1024;   // a secure connection needs more than the usual
constexpr int kPriority = 0x2B;
constexpr int kCore = 1;                     // the game runs on core 0

struct Job {
    Thread thread{};
    std::function<void()> work;
    std::atomic<bool> over{false};
};

struct Board {
    std::mutex mutex;
    std::list<Job> jobs;
};
Board& Jobs() {
    static auto* const board = new Board;   // never destroyed: one of the jobs may still be running when the game closes
    return *board;
}

void Run(void* arg) {
    Job& job = *static_cast<Job*>(arg);
    job.work();
    job.work = nullptr;
    job.over = true;
}

}  // namespace

bool InBackground(std::function<void()> work) {
    TidyBackground();
    Board& board = Jobs();
    const std::lock_guard<std::mutex> lock(board.mutex);
    Job& job = board.jobs.emplace_back();
    job.work = std::move(work);
    if (R_FAILED(threadCreate(&job.thread, Run, &job, nullptr, kStackBytes, kPriority, kCore))) {
        board.jobs.pop_back();
        return false;
    }
    if (R_FAILED(threadStart(&job.thread))) {
        threadClose(&job.thread);
        board.jobs.pop_back();
        return false;
    }
    return true;
}

void TidyBackground() {
    Board& board = Jobs();
    const std::lock_guard<std::mutex> lock(board.mutex);
    for (auto it = board.jobs.begin(); it != board.jobs.end();) {
        if (!it->over) {
            ++it;
            continue;
        }
        threadWaitForExit(&it->thread);
        threadClose(&it->thread);
        it = board.jobs.erase(it);
    }
}

uint32_t AnyNumber() {
    uint32_t n = 0;
    randomGet(&n, sizeof(n));
    return n;
}

#else

bool InBackground(std::function<void()> work) {
    std::thread(std::move(work)).detach();
    return true;
}

void TidyBackground() {}

uint32_t AnyNumber() {
    static std::random_device dice;
    return dice();
}

#endif

}  // namespace drag
