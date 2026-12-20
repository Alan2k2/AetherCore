#pragma once

#include <aether/core/config.hpp>
#include <aether/flags/feature_flags.hpp>
#include <aether/http/http.hpp>
#include <aether/metrics/metrics.hpp>
#include <aether/webhooks/webhooks.hpp>
#include <aether/workflows/workflow_engine.hpp>

namespace aether::modules::analytics {

class AnalyticsController {
public:
    AnalyticsController(const core::Config& cfg,
                        const metrics::MetricsCollector& metrics,
                        const flags::FeatureFlagEngine& flags,
                        const workflows::WorkflowEngine& workflows,
                        const webhooks::WebhookDispatcher& webhooks)
        : config_(cfg), metrics_(metrics), flags_(flags), workflows_(workflows), webhooks_(webhooks) {}

    http::Response prometheusHandler(http::Request&) const {
        http::Response res;
        res.statusCode = 200;
        res.statusText = "OK";
        res.headers["Content-Type"] = "text/plain; version=0.0.4; charset=utf-8";
        res.body = metrics_.prometheusText();
        return res;
    }

    http::Response jsonMetricsHandler(http::Request& req) const {
        return http::Response::ok(metrics_.snapshotJson(), "Live platform telemetry", req.requestId);
    }

    http::Response analyticsSummaryHandler(http::Request& req) const {
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        return http::Response::ok(
            http::JsonValue::object({
                {"platform", config_.appName},
                {"version", config_.version},
                {"organization_id", orgId},
                {"metrics", metrics_.snapshotJson()},
                {"active_flags_count", static_cast<int>(flags_.list().size())},
                {"recent_workflow_runs", workflows_.recentRuns(orgId)},
                {"recent_webhook_deliveries", webhooks_.recentDeliveries()}
            }),
            "Platform v2.0 analytics retrieved",
            req.requestId);
    }

private:
    const core::Config& config_;
    const metrics::MetricsCollector& metrics_;
    const flags::FeatureFlagEngine& flags_;
    const workflows::WorkflowEngine& workflows_;
    const webhooks::WebhookDispatcher& webhooks_;
};

} // namespace aether::modules::analytics
