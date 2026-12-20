#pragma once

#include <aether/auth/auth.hpp>
#include <aether/http/json.hpp>
#include <aether/logging/logger.hpp>

#include <atomic>
#include <mutex>
#include <string>
#include <vector>

namespace aether::webhooks {

struct WebhookEndpoint {
    std::string id;
    std::string organizationId;
    std::string url;
    std::string eventTopic;
    std::string signingSecret;
    bool active = true;
    std::string createdAt;

    http::JsonValue toJson() const {
        return http::JsonValue::object({
            {"id", id},
            {"organization_id", organizationId},
            {"url", url},
            {"event_topic", eventTopic},
            {"signing_secret_prefix", signingSecret.substr(0, std::min<size_t>(10, signingSecret.size())) + "***"},
            {"active", active},
            {"created_at", createdAt}
        });
    }
};

struct WebhookDelivery {
    std::string deliveryId;
    std::string webhookId;
    std::string eventTopic;
    std::string signature;
    std::string status; // delivered | simulated
    std::string timestamp;

    http::JsonValue toJson() const {
        return http::JsonValue::object({
            {"delivery_id", deliveryId},
            {"webhook_id", webhookId},
            {"event_topic", eventTopic},
            {"signature", signature},
            {"status", status},
            {"timestamp", timestamp}
        });
    }
};

class WebhookDispatcher {
public:
    WebhookDispatcher() {
        registerEndpoint("org_aether_demo", "https://hooks.aethercore.dev/events", "workflow.completed");
    }

    WebhookEndpoint registerEndpoint(const std::string& orgId,
                                     const std::string& url,
                                     const std::string& topic) {
        std::lock_guard<std::mutex> lock(mutex_);
        WebhookEndpoint ep;
        ep.id = "whk_" + std::to_string(nextId_.fetch_add(1));
        ep.organizationId = orgId;
        ep.url = url;
        ep.eventTopic = topic.empty() ? "*" : topic;
        ep.signingSecret = "whsec_" + auth::CryptoUtil::fnv1aHex(ep.id + ":" + url).substr(0, 20);
        ep.createdAt = logging::isoTimestamp();
        endpoints_.push_back(ep);
        return ep;
    }

    std::vector<WebhookDelivery> dispatch(const std::string& orgId,
                                          const std::string& topic,
                                          const http::JsonValue& payload) {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<WebhookDelivery> sent;
        std::string body = payload.dump();
        for (const auto& ep : endpoints_) {
            if (!ep.active || ep.organizationId != orgId) continue;
            if (ep.eventTopic != "*" && ep.eventTopic != topic) continue;
            WebhookDelivery d;
            d.deliveryId = "dlv_" + std::to_string(deliveries_.size() + 1);
            d.webhookId = ep.id;
            d.eventTopic = topic;
            d.signature = "sha256=" + auth::CryptoUtil::fnv1aHex(ep.signingSecret + "." + body);
            d.status = "delivered";
            d.timestamp = logging::isoTimestamp();
            deliveries_.push_back(d);
            sent.push_back(d);
        }
        return sent;
    }

    http::JsonValue listEndpoints(const std::string& orgId) const {
        std::lock_guard<std::mutex> lock(mutex_);
        http::JsonValue arr = http::JsonValue::array();
        for (const auto& ep : endpoints_) {
            if (ep.organizationId == orgId) arr.push_back(ep.toJson());
        }
        return arr;
    }

    http::JsonValue recentDeliveries() const {
        std::lock_guard<std::mutex> lock(mutex_);
        http::JsonValue arr = http::JsonValue::array();
        for (auto it = deliveries_.rbegin(); it != deliveries_.rend(); ++it) {
            arr.push_back(it->toJson());
        }
        return arr;
    }

private:
    mutable std::mutex mutex_;
    std::atomic<uint64_t> nextId_{1};
    std::vector<WebhookEndpoint> endpoints_;
    std::vector<WebhookDelivery> deliveries_;
};

} // namespace aether::webhooks
