#pragma once

#include <aether/auth/auth.hpp>
#include <aether/http/json.hpp>
#include <aether/logging/logger.hpp>

#include <algorithm>
#include <mutex>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace aether::flags {

struct FeatureFlag {
    std::string key;
    std::string description;
    bool enabled = false;
    int rolloutPercentage = 100; // 0..100
    std::set<std::string> allowedOrganizations;
    std::string updatedAt;

    http::JsonValue toJson() const {
        http::JsonValue orgs = http::JsonValue::array();
        for (const auto& o : allowedOrganizations) orgs.push_back(o);
        return http::JsonValue::object({
            {"key", key},
            {"description", description},
            {"enabled", enabled},
            {"rollout_percentage", rolloutPercentage},
            {"allowed_organizations", orgs},
            {"updated_at", updatedAt}
        });
    }
};

struct FlagEvaluation {
    std::string key;
    bool value = false;
    std::string reason;
    int bucket = 0;

    http::JsonValue toJson() const {
        return http::JsonValue::object({
            {"key", key},
            {"value", value},
            {"reason", reason},
            {"bucket", bucket}
        });
    }
};

class FeatureFlagEngine {
public:
    FeatureFlagEngine() {
        upsert("ai_streaming_v2", "Enable low-latency SSE/WebSocket AI token streaming", true, 100, {});
        upsert("strict_n_plus_one_guard", "Throw exceptions on repeated ORM relationship queries", true, 100, {});
        upsert("durable_workflows", "Enable multi-step DAG workflow execution engine", true, 100, {});
        upsert("graphql_gateway", "Expose unified GraphQL query gateway at /graphql", true, 100, {});
        upsert("canary_rag_reranker", "Experimental semantic reranker for RAG chunks", true, 25, {"org_aether_demo"});
    }

    FeatureFlag upsert(const std::string& key,
                       const std::string& description,
                       bool enabled,
                       int rolloutPercentage,
                       const std::set<std::string>& allowedOrgs = {}) {
        std::lock_guard<std::mutex> lock(mutex_);
        FeatureFlag f;
        f.key = key;
        f.description = description;
        f.enabled = enabled;
        f.rolloutPercentage = std::clamp(rolloutPercentage, 0, 100);
        f.allowedOrganizations = allowedOrgs;
        f.updatedAt = logging::isoTimestamp();
        flags_[key] = f;
        return f;
    }

    FlagEvaluation evaluate(const std::string& key,
                            const std::string& orgId,
                            const std::string& subjectId = "") const {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = flags_.find(key);
        if (it == flags_.end()) {
            return {key, false, "flag_not_found", 0};
        }
        const auto& flag = it->second;
        if (!flag.enabled) {
            return {key, false, "kill_switch_off", 0};
        }
        if (!flag.allowedOrganizations.empty() && flag.allowedOrganizations.count(orgId) > 0) {
            return {key, true, "organization_allowlist", 0};
        }
        if (flag.rolloutPercentage >= 100) {
            return {key, true, "full_rollout", 0};
        }
        if (flag.rolloutPercentage <= 0) {
            return {key, false, "zero_rollout", 0};
        }

        // Deterministic percentage bucketing (0..99)
        std::string hashInput = key + ":" + orgId + ":" + subjectId;
        std::string hex = auth::CryptoUtil::fnv1aHex(hashInput);
        int bucket = static_cast<int>(std::stoul(hex.substr(0, 6), nullptr, 16) % 100);
        bool active = bucket < flag.rolloutPercentage;
        return {key, active, active ? "percentage_rollout_match" : "percentage_rollout_miss", bucket};
    }

    std::vector<FeatureFlag> list() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<FeatureFlag> out;
        for (const auto& [_, f] : flags_) out.push_back(f);
        return out;
    }

private:
    mutable std::mutex mutex_;
    std::unordered_map<std::string, FeatureFlag> flags_;
};

} // namespace aether::flags
