#include <aether/core/config.hpp>
#include <aether/logging/logger.hpp>
#include <aether/queue/queue.hpp>

#include <atomic>
#include <chrono>
#include <csignal>
#include <thread>

namespace {
std::atomic<bool> gRunning{true};
void handleSignal(int) { gRunning = false; }
} // namespace

int main() {
    using namespace aether;
    auto config = core::Config::load("aether.config");
    logging::Logger logger("aether-worker");
    queue::JobQueue localQueue;

    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);

    logger.info("AetherCore C++ Worker started",
                {{"env", config.env}, {"version", config.version}});

    // Seed an initial startup maintenance job
    localQueue.enqueue("ai.knowledge_base.warmup", "org_aether_demo",
                       http::JsonValue::object({{"source", "startup"}}));

    while (gRunning) {
        auto job = localQueue.pop();
        if (job) {
            logger.info("Processing background job",
                        {{"job_id", job->id}, {"type", job->type}, {"org", job->organizationId}});
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            localQueue.markCompleted(job->id, "processed");
            logger.info("Completed background job", {{"job_id", job->id}});
        } else {
            std::this_thread::sleep_for(std::chrono::seconds(2));
        }
    }

    logger.info("AetherCore C++ Worker shutting down gracefully");
    return 0;
}
