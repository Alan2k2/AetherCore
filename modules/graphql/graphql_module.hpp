#pragma once

#include <aether/core/config.hpp>
#include <aether/flags/feature_flags.hpp>
#include <aether/http/http.hpp>
#include <aether/metrics/metrics.hpp>
#include <aether/workflows/workflow_engine.hpp>
#include <projects/project_module.hpp>

#include <string>

namespace aether::modules::graphql {

class GraphQLController {
public:
    GraphQLController(const core::Config& cfg,
                      const projects::ProjectService& projects,
                      const flags::FeatureFlagEngine& flags,
                      const workflows::WorkflowEngine& workflows,
                      const metrics::MetricsCollector& metrics)
        : config_(cfg), projects_(projects), flags_(flags), workflows_(workflows), metrics_(metrics) {}

    http::Response executeHandler(http::Request& req) const {
        auto body = req.json();
        std::string query = body.at("query").asString();
        if (query.empty()) {
            throw core::ValidationException("GraphQL request must include a 'query' string.");
        }

        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        http::JsonValue data = http::JsonValue::object();

        if (query.find("health") != std::string::npos) {
            data["health"] = http::JsonValue::object({
                {"status", "healthy"},
                {"service", "aether-api"},
                {"version", config_.version},
                {"runtime", "C++20"}
            });
        }

        if (query.find("projects") != std::string::npos) {
            http::JsonValue arr = http::JsonValue::array();
            for (const auto& p : projects_.list(orgId)) arr.push_back(p.toJson());
            data["projects"] = arr;
        }

        if (query.find("flags") != std::string::npos) {
            http::JsonValue arr = http::JsonValue::array();
            for (const auto& f : flags_.list()) arr.push_back(f.toJson());
            data["flags"] = arr;
        }

        if (query.find("workflows") != std::string::npos) {
            data["workflows"] = workflows_.listDefinitions();
        }

        if (query.find("metrics") != std::string::npos) {
            data["metrics"] = metrics_.snapshotJson();
        }

        return http::Response::rawJson(
            http::JsonValue::object({
                {"data", data},
                {"extensions", http::JsonValue::object({
                    {"request_id", req.requestId},
                    {"engine", "AetherCore GraphQL v2.0"}
                })}
            }),
            200);
    }

private:
    const core::Config& config_;
    const projects::ProjectService& projects_;
    const flags::FeatureFlagEngine& flags_;
    const workflows::WorkflowEngine& workflows_;
    const metrics::MetricsCollector& metrics_;
};

} // namespace aether::modules::graphql
