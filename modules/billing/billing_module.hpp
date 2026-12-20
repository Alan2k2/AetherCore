#pragma once

#include <aether/http/http.hpp>

namespace aether::modules::billing {

class BillingController {
public:
    http::Response summaryHandler(http::Request& req) const {
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        return http::Response::ok(
            http::JsonValue::object({
                {"organization_id", orgId},
                {"plan", "Pro AI Platform"},
                {"status", "active"},
                {"monthly_requests_used", 48210},
                {"monthly_requests_limit", 1000000},
                {"ai_tokens_used", 184500},
                {"ai_tokens_limit", 5000000}
            }),
            "Billing summary retrieved",
            req.requestId);
    }
};

} // namespace aether::modules::billing
