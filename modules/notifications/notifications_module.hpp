#pragma once

#include <aether/http/http.hpp>
#include <aether/logging/logger.hpp>

#include <mutex>
#include <string>
#include <vector>

namespace aether::modules::notifications {

struct Notification {
    std::string id;
    std::string organizationId;
    std::string title;
    std::string severity;
    bool read = false;
    std::string createdAt;
};

class NotificationController {
public:
    NotificationController() {
        items_.push_back({"ntf_1", "org_aether_demo", "AetherCore C++ Runtime v0.1.0 online", "info", false, logging::isoTimestamp()});
        items_.push_back({"ntf_2", "org_aether_demo", "N+1 Query Prevention strict mode enabled", "success", false, logging::isoTimestamp()});
    }

    http::Response listHandler(http::Request& req) const {
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        std::lock_guard<std::mutex> lock(mutex_);
        http::JsonValue arr = http::JsonValue::array();
        for (const auto& n : items_) {
            if (n.organizationId == orgId) {
                arr.push_back(http::JsonValue::object({
                    {"id", n.id},
                    {"title", n.title},
                    {"severity", n.severity},
                    {"read", n.read},
                    {"created_at", n.createdAt}
                }));
            }
        }
        return http::Response::ok(arr, "Notifications retrieved", req.requestId);
    }

private:
    mutable std::mutex mutex_;
    std::vector<Notification> items_;
};

} // namespace aether::modules::notifications
