#pragma once

#include <aether/http/json.hpp>
#include <aether/logging/logger.hpp>

#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace aether::websocket {

struct RealtimeMessage {
    std::string channel;
    std::string event;
    http::JsonValue data;
    std::string timestamp;
};

class RealtimeHub {
public:
    void publish(const std::string& channel,
                 const std::string& event,
                 const http::JsonValue& data) {
        std::lock_guard<std::mutex> lock(mutex_);
        RealtimeMessage msg{channel, event, data, logging::isoTimestamp()};
        auto& list = channels_[channel];
        list.push_back(std::move(msg));
        if (list.size() > 100) list.erase(list.begin());
    }

    std::vector<RealtimeMessage> history(const std::string& channel) const {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = channels_.find(channel);
        return it != channels_.end() ? it->second : std::vector<RealtimeMessage>{};
    }

    static std::string formatSseEvent(const RealtimeMessage& msg) {
        http::JsonValue payload = http::JsonValue::object({
            {"channel", msg.channel},
            {"event", msg.event},
            {"data", msg.data},
            {"timestamp", msg.timestamp}
        });
        return "event: " + msg.event + "\ndata: " + payload.dump() + "\n\n";
    }

private:
    mutable std::mutex mutex_;
    std::unordered_map<std::string, std::vector<RealtimeMessage>> channels_;
};

} // namespace aether::websocket
