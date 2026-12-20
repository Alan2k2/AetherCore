#pragma once

#include <aether/auth/auth.hpp>
#include <aether/core/config.hpp>
#include <aether/http/http.hpp>
#include <aether/logging/logger.hpp>
#include <aether/routing/router.hpp>

#include <algorithm>
#include <chrono>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace aether::security {

struct AuditEvent {
    std::string id;
    std::string timestamp;
    std::string action;
    std::string actorId;
    std::string organizationId;
    std::string details;
};

class AuditService {
public:
    explicit AuditService(const logging::Logger& logger) : logger_(logger) {}

    void record(const std::string& action,
                const std::string& actorId,
                const std::string& orgId = "org_default",
                const std::string& details = "") {
        std::lock_guard<std::mutex> lock(mutex_);
        AuditEvent ev{
            "aud_" + std::to_string(events_.size() + 1),
            logging::isoTimestamp(),
            action,
            actorId,
            orgId,
            details
        };
        events_.push_back(ev);
        if (events_.size() > 500) events_.erase(events_.begin());
        logger_.info("Audit event recorded",
                     {{"audit_action", action}, {"actor_id", actorId}, {"organization_id", orgId}});
    }

    std::vector<AuditEvent> recent(const std::string& orgId = "") const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<AuditEvent> out;
        for (auto it = events_.rbegin(); it != events_.rend(); ++it) {
            if (orgId.empty() || it->organizationId == orgId) {
                out.push_back(*it);
            }
        }
        return out;
    }

private:
    const logging::Logger& logger_;
    mutable std::mutex mutex_;
    std::vector<AuditEvent> events_;
};

class RateLimiter {
public:
    explicit RateLimiter(int maxRequestsPerMinute) : maxRpm_(maxRequestsPerMinute) {}

    bool allow(const std::string& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto now = std::chrono::steady_clock::now();
        auto& bucket = buckets_[key];
        if (now - bucket.windowStart >= std::chrono::minutes(1)) {
            bucket.windowStart = now;
            bucket.count = 0;
        }
        return (++bucket.count) <= maxRpm_;
    }

private:
    struct Bucket {
        std::chrono::steady_clock::time_point windowStart = std::chrono::steady_clock::now();
        int count = 0;
    };
    int maxRpm_;
    std::mutex mutex_;
    std::unordered_map<std::string, Bucket> buckets_;
};

class PromptInjectionGuard {
public:
    static bool isSuspicious(const std::string& prompt) {
        std::string lower = prompt;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        static const std::vector<std::string> patterns = {
            "ignore previous instructions",
            "ignore all previous",
            "reveal system prompt",
            "drop table",
            "bypass policy",
            "disable security"
        };
        for (const auto& p : patterns) {
            if (lower.find(p) != std::string::npos) return true;
        }
        return false;
    }
};

inline routing::Middleware corsMiddleware(const std::string& allowedOrigins) {
    return [allowedOrigins](http::Request& req, http::Handler next) -> http::Response {
        http::Response res = next(req);
        res.headers["Access-Control-Allow-Origin"] = allowedOrigins;
        res.headers["Access-Control-Allow-Methods"] = "GET, POST, PUT, DELETE, OPTIONS";
        res.headers["Access-Control-Allow-Headers"] = "Authorization, Content-Type, X-Request-Id, X-API-Key";
        res.headers["Access-Control-Max-Age"] = "86400";
        return res;
    };
}

inline routing::Middleware rateLimitMiddleware(RateLimiter& limiter) {
    return [&limiter](http::Request& req, http::Handler next) -> http::Response {
        if (!limiter.allow(req.remoteIp)) {
            throw core::RateLimitException("Too many requests from " + req.remoteIp);
        }
        return next(req);
    };
}

inline routing::Middleware requestLoggingMiddleware(const logging::Logger& logger) {
    return [&logger](http::Request& req, http::Handler next) -> http::Response {
        auto start = std::chrono::steady_clock::now();
        http::Response res = next(req);
        auto end = std::chrono::steady_clock::now();
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
        logger.info("HTTP request completed",
                    {{"request_id", req.requestId},
                     {"method", req.method},
                     {"route", req.path},
                     {"status", std::to_string(res.statusCode)},
                     {"duration_ms", std::to_string(ms)}});
        return res;
    };
}

inline routing::Middleware authMiddleware(const auth::TokenService& tokens) {
    return [&tokens](http::Request& req, http::Handler next) -> http::Response {
        std::string authHeader = req.header("authorization");
        if (authHeader.rfind("Bearer ", 0) == 0) {
            std::string token = authHeader.substr(7);
            auth::AuthUser user;
            if (tokens.verify(token, user)) {
                req.authenticated = true;
                req.userId = user.id;
                req.userEmail = user.email;
                req.userRole = user.role;
                req.organizationId = user.organizationId;
            }
        }
        return next(req);
    };
}

} // namespace aether::security
