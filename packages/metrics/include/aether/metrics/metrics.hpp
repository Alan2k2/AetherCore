#pragma once

#include <aether/http/json.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace aether::metrics {

class MetricsCollector {
public:
    MetricsCollector() : startTime_(std::chrono::steady_clock::now()) {}

    void recordRequest(const std::string& route, int statusCode, double latencyMs) {
        totalRequests_.fetch_add(1);
        if (statusCode >= 400) totalErrors_.fetch_add(1);

        std::lock_guard<std::mutex> lock(mutex_);
        routeCounts_[route]++;
        latenciesMs_.push_back(latencyMs);
        if (latenciesMs_.size() > 1000) latenciesMs_.erase(latenciesMs_.begin());
    }

    void recordAiTokens(int promptTokens, int completionTokens) {
        aiPromptTokens_.fetch_add(promptTokens);
        aiCompletionTokens_.fetch_add(completionTokens);
        aiRequests_.fetch_add(1);
    }

    void recordPromptBlocked() { promptInjectionsBlocked_.fetch_add(1); }
    void recordWorkflowRun() { workflowRuns_.fetch_add(1); }

    double uptimeSeconds() const {
        auto now = std::chrono::steady_clock::now();
        return std::chrono::duration<double>(now - startTime_).count();
    }

    http::JsonValue snapshotJson() const {
        std::lock_guard<std::mutex> lock(mutex_);
        double avgMs = 0.0;
        double p95Ms = 0.0;
        if (!latenciesMs_.empty()) {
            double sum = 0.0;
            for (double v : latenciesMs_) sum += v;
            avgMs = sum / static_cast<double>(latenciesMs_.size());
            std::vector<double> sorted = latenciesMs_;
            std::sort(sorted.begin(), sorted.end());
            size_t idx = static_cast<size_t>(sorted.size() * 0.95);
            if (idx >= sorted.size()) idx = sorted.size() - 1;
            p95Ms = sorted[idx];
        }

        http::JsonValue routes = http::JsonValue::object();
        for (const auto& [r, c] : routeCounts_) {
            routes[r] = static_cast<int>(c);
        }

        return http::JsonValue::object({
            {"uptime_seconds", static_cast<int>(uptimeSeconds())},
            {"total_requests", static_cast<int>(totalRequests_.load())},
            {"total_errors", static_cast<int>(totalErrors_.load())},
            {"avg_latency_ms", avgMs},
            {"p95_latency_ms", p95Ms},
            {"ai_requests", static_cast<int>(aiRequests_.load())},
            {"ai_prompt_tokens", static_cast<int>(aiPromptTokens_.load())},
            {"ai_completion_tokens", static_cast<int>(aiCompletionTokens_.load())},
            {"prompt_injections_blocked", static_cast<int>(promptInjectionsBlocked_.load())},
            {"workflow_runs", static_cast<int>(workflowRuns_.load())},
            {"route_counts", routes}
        });
    }

    std::string prometheusText() const {
        std::ostringstream oss;
        oss << "# HELP aethercore_uptime_seconds Process uptime in seconds\n"
            << "# TYPE aethercore_uptime_seconds gauge\n"
            << "aethercore_uptime_seconds " << static_cast<int>(uptimeSeconds()) << "\n"
            << "# HELP aethercore_http_requests_total Total HTTP requests processed\n"
            << "# TYPE aethercore_http_requests_total counter\n"
            << "aethercore_http_requests_total " << totalRequests_.load() << "\n"
            << "# HELP aethercore_http_errors_total Total HTTP 4xx/5xx responses\n"
            << "# TYPE aethercore_http_errors_total counter\n"
            << "aethercore_http_errors_total " << totalErrors_.load() << "\n"
            << "# HELP aethercore_ai_tokens_total Total AI tokens processed\n"
            << "# TYPE aethercore_ai_tokens_total counter\n"
            << "aethercore_ai_tokens_total " << (aiPromptTokens_.load() + aiCompletionTokens_.load()) << "\n"
            << "# HELP aethercore_prompt_injections_blocked_total Blocked prompt injection attempts\n"
            << "# TYPE aethercore_prompt_injections_blocked_total counter\n"
            << "aethercore_prompt_injections_blocked_total " << promptInjectionsBlocked_.load() << "\n"
            << "# HELP aethercore_workflow_runs_total Total durable workflow executions\n"
            << "# TYPE aethercore_workflow_runs_total counter\n"
            << "aethercore_workflow_runs_total " << workflowRuns_.load() << "\n";
        return oss.str();
    }

private:
    std::chrono::steady_clock::time_point startTime_;
    std::atomic<uint64_t> totalRequests_{0};
    std::atomic<uint64_t> totalErrors_{0};
    std::atomic<uint64_t> aiRequests_{0};
    std::atomic<uint64_t> aiPromptTokens_{0};
    std::atomic<uint64_t> aiCompletionTokens_{0};
    std::atomic<uint64_t> promptInjectionsBlocked_{0};
    std::atomic<uint64_t> workflowRuns_{0};
    mutable std::mutex mutex_;
    std::unordered_map<std::string, uint64_t> routeCounts_;
    std::vector<double> latenciesMs_;
};

} // namespace aether::metrics
