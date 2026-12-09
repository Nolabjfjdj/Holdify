#pragma once

#include <cstddef>
#include <mutex>
#include <string>
#include <utility>
#include <cstdint>
#include "../verification/input_plan.hpp"
#include <thread>
#include <vector>

namespace holdify::solver {

enum class State {
    Idle,
    Running,
    Solved,
    Partial,
    Failed,
    Cancelled
};

struct Checkpoint {
    std::uint64_t call = 0;
    std::size_t index = 0;
    long long startTick = 0;
    long long endTick = 0;
    std::vector<std::pair<long long, int>> edges;
};

struct Snapshot {
    State state = State::Idle;
    bool running = false;
    int exitCode = -1;
    int verdict = -1;
    long long tick = 0;
    long long horizon = 0;
    double x = 0.0;
    std::size_t alive = 0;
    std::string message;
    std::string plan;
    std::vector<verification::InputEdge> edges;
};

class Service {
public:
    static Service& get();

    bool start(const std::string& levelCsv);
    void cancel();
    Snapshot snapshot() const;
    bool nextCheckpoint(Checkpoint& checkpoint);
    bool passCheckpoint(std::uint64_t call, std::size_t index);

    Service(const Service&) = delete;
    Service& operator=(const Service&) = delete;

private:
    Service() = default;
    ~Service();

    void run(std::string levelCsv, std::string planPath);

    mutable std::mutex m_mutex;
    std::thread m_worker;
    Snapshot m_snapshot;
    bool m_cancelRequested = false;
};

}
