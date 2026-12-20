#pragma once

#include <aether/http/json.hpp>
#include <aether/logging/logger.hpp>

#include <atomic>
#include <mutex>
#include <optional>
#include <queue>
#include <string>
#include <unordered_map>
#include <vector>

namespace aether::queue {

struct Job {
    std::string id;
    std::string type;
    std::string organizationId;
    http::JsonValue payload;
    std::string status = "queued"; // queued | processing | completed | failed
    std::string createdAt;
    std::string result;
};

class JobQueue {
public:
    Job enqueue(const std::string& type,
                const std::string& orgId,
                const http::JsonValue& payload) {
        std::lock_guard<std::mutex> lock(mutex_);
        Job job;
        job.id = "job_" + std::to_string(nextId_.fetch_add(1));
        job.type = type;
        job.organizationId = orgId;
        job.payload = payload;
        job.status = "queued";
        job.createdAt = logging::isoTimestamp();

        pending_.push(job.id);
        jobs_[job.id] = job;
        return job;
    }

    std::optional<Job> pop() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (pending_.empty()) return std::nullopt;
        std::string id = pending_.front();
        pending_.pop();
        jobs_[id].status = "processing";
        return jobs_[id];
    }

    void markCompleted(const std::string& jobId, const std::string& result = "ok") {
        std::lock_guard<std::mutex> lock(mutex_);
        if (jobs_.count(jobId)) {
            jobs_[jobId].status = "completed";
            jobs_[jobId].result = result;
        }
    }

    void markFailed(const std::string& jobId, const std::string& error) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (jobs_.count(jobId)) {
            jobs_[jobId].status = "failed";
            jobs_[jobId].result = error;
        }
    }

    std::optional<Job> find(const std::string& jobId) const {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = jobs_.find(jobId);
        if (it == jobs_.end()) return std::nullopt;
        return it->second;
    }

    std::vector<Job> listForOrg(const std::string& orgId) const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Job> out;
        for (const auto& [_, j] : jobs_) {
            if (orgId.empty() || j.organizationId == orgId) out.push_back(j);
        }
        return out;
    }

private:
    mutable std::mutex mutex_;
    std::atomic<uint64_t> nextId_{100};
    std::queue<std::string> pending_;
    std::unordered_map<std::string, Job> jobs_;
};

} // namespace aether::queue
