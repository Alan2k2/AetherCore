#pragma once

#include <aether/http/json.hpp>

#include <functional>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace aether::events {

using EventHandler = std::function<void(const std::string& eventName, const http::JsonValue& payload)>;

class EventBus {
public:
    void subscribe(const std::string& eventName, EventHandler handler) {
        std::lock_guard<std::mutex> lock(mutex_);
        subscribers_[eventName].push_back(std::move(handler));
    }

    void publish(const std::string& eventName, const http::JsonValue& payload) const {
        std::vector<EventHandler> handlers;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            auto it = subscribers_.find(eventName);
            if (it != subscribers_.end()) {
                handlers = it->second;
            }
        }
        for (const auto& handler : handlers) {
            handler(eventName, payload);
        }
    }

private:
    mutable std::mutex mutex_;
    std::unordered_map<std::string, std::vector<EventHandler>> subscribers_;
};

} // namespace aether::events
