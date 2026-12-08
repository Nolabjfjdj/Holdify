#pragma once

#include <cstddef>
#include <mutex>
#include <string>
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
};

class Service {
public:
    static Service& get();

    bool start(const std::string& levelCsv);
    void cancel();
    Snapshot snapshot() const;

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
