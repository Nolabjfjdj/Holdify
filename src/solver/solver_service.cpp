#include "solver_service.hpp"

#include "../verification/input_plan.hpp"

#include <Geode/Geode.hpp>

#include <dpcore.hpp>

#include <chrono>
#include <exception>
#include <filesystem>
#include <mutex>
#include <sstream>
#include <thread>
#include <utility>

namespace holdify::solver {

Service& Service::get() {
    static Service instance;
    return instance;
}

Service::~Service() {
    cancel();
    if (m_worker.joinable()) {
        m_worker.join();
    }
}

bool Service::start(const std::string& levelCsv) {
    std::lock_guard<std::mutex> lock(m_mutex);

    if (m_snapshot.running) {
        return false;
    }

    if (m_worker.joinable()) {
        m_worker.join();
    }

    const auto stats = dpcore::statsFromCsv(levelCsv);
    if (!stats.ok || !stats.unsupported.empty()) {
        m_snapshot = Snapshot{};
        m_snapshot.state = State::Failed;
        m_snapshot.message = stats.unsupported.empty()
            ? "The solver could not parse the level data."
            : stats.unsupported;
        return false;
    }

    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = geode::Mod::get()->getSaveDir()
        / ("holdify-plan-" + std::to_string(stamp) + ".txt");

    m_cancelRequested = false;
    m_snapshot = Snapshot{};
    m_snapshot.state = State::Running;
    m_snapshot.running = true;
    m_snapshot.message = "Searching for a candidate input sequence.";

    m_worker = std::thread(&Service::run, this, levelCsv, path.string());
    return true;
}

void Service::cancel() {
    bool shouldCancel = false;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        shouldCancel = m_snapshot.running;
        if (shouldCancel) {
            m_cancelRequested = true;
        }
    }

    if (shouldCancel) {
        dpcore::cancel(true);
    }
}

bool Service::nextCheckpoint(Checkpoint& checkpoint) {
    dpcore::SolveCheckpoint next;
    if (!dpcore::nextCheckpoint(next)) {
        return false;
    }

    checkpoint.call = next.call;
    checkpoint.index = next.index;
    checkpoint.startTick = next.t0;
    checkpoint.endTick = next.tick;
    checkpoint.edges = std::move(next.edges);
    return true;
}

bool Service::passCheckpoint(std::uint64_t call, std::size_t index) {
    return dpcore::passCheckpoint(call, index);
}

Snapshot Service::snapshot() const {
    Snapshot result;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        result = m_snapshot;
    }

    if (result.running) {
        const auto progress = dpcore::progress();
        result.tick = progress.tick;
        result.horizon = progress.horizon;
        result.x = progress.x;
        result.alive = progress.alive;
    }

    return result;
}

void Service::run(std::string levelCsv, std::string planPath) {
    dpcore::cancel(false);

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_cancelRequested) {
            m_snapshot.state = State::Cancelled;
            m_snapshot.running = false;
            m_snapshot.message = "Search cancelled before it started.";
            return;
        }
    }

    int exitCode = -1;
    dpcore::SolveOutcome outcome;

    try {
        std::error_code ec;
        std::filesystem::remove(planPath, ec);

        exitCode = dpcore::solveInProcess(
            levelCsv,
            {"--out", planPath}
        );
        outcome = dpcore::outcome();
    } catch (const std::exception& error) {
        dpcore::cancel(false);
        std::lock_guard<std::mutex> lock(m_mutex);
        m_snapshot.state = State::Failed;
        m_snapshot.running = false;
        m_snapshot.exitCode = exitCode;
        m_snapshot.message = error.what();
        return;
    } catch (...) {
        dpcore::cancel(false);
        std::lock_guard<std::mutex> lock(m_mutex);
        m_snapshot.state = State::Failed;
        m_snapshot.running = false;
        m_snapshot.exitCode = exitCode;
        m_snapshot.message = "The solver stopped because of an unknown error.";
        return;
    }

    std::string plan;
    if (outcome.verdict == dpcore::OutcomeSolved) {
        dpcore::readFileBytes(planPath, plan);
    }

    std::error_code ec;
    std::filesystem::remove(planPath, ec);
    dpcore::releaseCaches();
    dpcore::cancel(false);

    std::lock_guard<std::mutex> lock(m_mutex);
    m_snapshot.running = false;
    m_snapshot.exitCode = exitCode;
    m_snapshot.verdict = outcome.verdict;
    m_snapshot.plan = std::move(plan);

    if (m_cancelRequested || outcome.verdict == dpcore::OutcomeCancelled) {
        m_snapshot.state = State::Cancelled;
        m_snapshot.message = "Search cancelled.";
    } else if (outcome.verdict == dpcore::OutcomeSolved && !m_snapshot.plan.empty()) {
        const auto parsed = verification::parseInputPlan(m_snapshot.plan);
        if (!parsed.ok) {
            m_snapshot.state = State::Failed;
            m_snapshot.message = "The solver plan cannot be replayed safely: " + parsed.error;
        } else {
            m_snapshot.edges = parsed.edges;
            m_snapshot.state = State::Solved;
            m_snapshot.message = "A single-player candidate plan was parsed. It still needs in-game verification.";
        }
    } else if (outcome.verdict == dpcore::OutcomePartial) {
        m_snapshot.state = State::Partial;
        m_snapshot.message = "The search found a partial route, not a verified clear.";
    } else {
        m_snapshot.state = State::Failed;
        if (!outcome.unsupported.empty()) {
            m_snapshot.message = outcome.unsupported;
        } else {
            std::ostringstream diagnostic;
            diagnostic << "No complete candidate plan was found.";

            if (outcome.deepT >= 0) {
                diagnostic << " Search reached tick " << outcome.deepT;
                if (outcome.deepX >= 0.0) {
                    diagnostic << " (x=" << outcome.deepX << ")";
                }
                diagnostic << ".";
            } else {
                diagnostic << " The search did not publish a surviving progress point.";
            }

            if (outcome.capHits > 0) {
                diagnostic << " Search capacity limit hit " << outcome.capHits << " time(s).";
            }

            if (outcome.workStates > 0) {
                diagnostic << " States processed: " << outcome.workStates << ".";
            }

            if (outcome.resimWhy && outcome.resimWhy[0] != '\\0') {
                diagnostic << " Candidate replay stopped because: " << outcome.resimWhy << ".";
                if (outcome.resimDead >= 0) {
                    diagnostic << " Replay tick: " << outcome.resimDead << ".";
                }
            }

            m_snapshot.message = diagnostic.str();
        }
    }
}

}
