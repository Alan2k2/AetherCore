#pragma once

#include <chrono>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

namespace aether::cache {

class CacheStore {
public:
    virtual ~CacheStore() = default;
    virtual void set(const std::string& key, const std::string& value, int ttlSeconds = 300) = 0;
    virtual std::optional<std::string> get(const std::string& key) = 0;
    virtual void del(const std::string& key) = 0;
};

class MemoryCache : public CacheStore {
public:
    void set(const std::string& key, const std::string& value, int ttlSeconds = 300) override {
        std::lock_guard<std::mutex> lock(mutex_);
        auto expiry = std::chrono::steady_clock::now() + std::chrono::seconds(ttlSeconds);
        entries_[key] = Entry{value, expiry};
    }

    std::optional<std::string> get(const std::string& key) override {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = entries_.find(key);
        if (it == entries_.end()) return std::nullopt;
        if (std::chrono::steady_clock::now() > it->second.expiresAt) {
            entries_.erase(it);
            return std::nullopt;
        }
        return it->second.value;
    }

    void del(const std::string& key) override {
        std::lock_guard<std::mutex> lock(mutex_);
        entries_.erase(key);
    }

private:
    struct Entry {
        std::string value;
        std::chrono::steady_clock::time_point expiresAt;
    };
    std::mutex mutex_;
    std::unordered_map<std::string, Entry> entries_;
};

} // namespace aether::cache
