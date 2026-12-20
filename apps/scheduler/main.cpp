#include <aether/core/config.hpp>
#include <aether/logging/logger.hpp>

#include <atomic>
#include <chrono>
#include <csignal>
#include <thread>
#include <vector>

namespace {
std::atomic<bool> gRunning{true};
void handleSignal(int) { gRunning = false; }
} // namespace

int main() {
    using namespace aether;
    auto config = core::Config::load("aether.config");
    logging::Logger logger("aether-scheduler");

    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);

    struct ScheduledTask {
        std::string name;
        int intervalSeconds;
        int elapsedSeconds = 0;
    };

    std::vector<ScheduledTask> tasks{
        {"database.cleanup_expired_sessions", 300, 0},
        {"billing.subscription_check", 600, 0},
        {"ai.knowledge_base_sync", 900, 0}
    };

    logger.info("AetherCore C++ Scheduler started",
                {{"env", config.env}, {"task_count", std::to_string(tasks.size())}});

    while (gRunning) {
        std::this_thread::sleep_for(std::chrono::seconds(5));
        for (auto& task : tasks) {
            task.elapsedSeconds += 5;
            if (task.elapsedSeconds >= task.intervalSeconds) {
                task.elapsedSeconds = 0;
                logger.info("Executing scheduled task", {{"task", task.name}});
            }
        }
    }

    logger.info("AetherCore C++ Scheduler shutting down gracefully");
    return 0;
}
