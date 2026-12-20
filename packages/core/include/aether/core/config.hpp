#pragma once

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace aether::core {

class AetherException : public std::runtime_error {
public:
    AetherException(std::string code, std::string message, int statusCode = 500)
        : std::runtime_error(message), code_(std::move(code)), statusCode_(statusCode) {}

    const std::string& code() const noexcept { return code_; }
    int statusCode() const noexcept { return statusCode_; }

private:
    std::string code_;
    int statusCode_;
};

class ValidationException : public AetherException {
public:
    explicit ValidationException(std::string message)
        : AetherException("VALIDATION_ERROR", std::move(message), 400) {}
};

class UnauthorizedException : public AetherException {
public:
    explicit UnauthorizedException(std::string message = "Authentication required")
        : AetherException("UNAUTHORIZED", std::move(message), 401) {}
};

class ForbiddenException : public AetherException {
public:
    explicit ForbiddenException(std::string message = "Access denied")
        : AetherException("FORBIDDEN", std::move(message), 403) {}
};

class NotFoundException : public AetherException {
public:
    explicit NotFoundException(std::string message = "Resource not found")
        : AetherException("NOT_FOUND", std::move(message), 404) {}
};

class DuplicateResourceException : public AetherException {
public:
    explicit DuplicateResourceException(std::string message = "Resource already exists")
        : AetherException("CONFLICT", std::move(message), 409) {}
};

class RateLimitException : public AetherException {
public:
    explicit RateLimitException(std::string message = "Rate limit exceeded")
        : AetherException("RATE_LIMITED", std::move(message), 429) {}
};

class NPlusOneQueryException : public AetherException {
public:
    explicit NPlusOneQueryException(std::string message)
        : AetherException("N_PLUS_ONE_DETECTED", std::move(message), 500) {}
};

struct Config {
    std::string appName = "AetherCore";
    std::string version = "2.0.0";
    std::string env = "production";
    std::string host = "0.0.0.0";
    int port = 8080;
    int realtimePort = 8081;

    std::string databaseDriver = "postgresql";
    std::string databaseUrl;
    std::string redisUrl;
    std::string chromaUrl;
    bool dbStrictMode = true;
    bool preventNPlusOne = true;
    int slowQueryThresholdMs = 100;

    std::string jwtSecret = "aethercore-dev-secret-change-in-prod";
    std::string corsAllowedOrigins = "*";
    int rateLimitRpm = 120;
    bool strictTenantIsolation = true;

    std::string aiProvider = "openai-compatible";
    std::string aiApiKey;
    std::string aiBaseUrl = "https://api.openai.com/v1";
    std::string aiDefaultModel = "gpt-4o-mini";
    bool promptInjectionGuard = true;

    static std::string getEnv(const char* name, const std::string& fallback = "") {
        const char* val = std::getenv(name);
        return (val && *val) ? std::string(val) : fallback;
    }

    static Config load(const std::string& configPath = "aether.config") {
        Config cfg;
        std::ifstream file(configPath);
        if (file.is_open()) {
            std::string line;
            while (std::getline(file, line)) {
                auto pos = line.find(':');
                if (pos == std::string::npos) continue;
                std::string key = trim(line.substr(0, pos));
                std::string val = trim(line.substr(pos + 1));
                if (val.empty() || key[0] == '#') continue;
                if (key == "name") cfg.appName = val;
                else if (key == "version") cfg.version = val;
                else if (key == "env") cfg.env = val;
                else if (key == "host") cfg.host = val;
                else if (key == "port") cfg.port = std::stoi(val);
                else if (key == "strict_mode") cfg.dbStrictMode = (val == "true");
                else if (key == "prevent_n_plus_one") cfg.preventNPlusOne = (val == "true");
                else if (key == "slow_query_threshold_ms") cfg.slowQueryThresholdMs = std::stoi(val);
                else if (key == "rate_limit_requests_per_minute") cfg.rateLimitRpm = std::stoi(val);
                else if (key == "prompt_injection_guard") cfg.promptInjectionGuard = (val == "true");
            }
        }

        // Environment variables override file config (Render injects PORT)
        cfg.env = getEnv("AETHER_ENV", cfg.env);
        cfg.host = getEnv("HOST", cfg.host);
        std::string portEnv = getEnv("PORT", "");
        if (!portEnv.empty()) {
            cfg.port = std::stoi(portEnv);
        }
        std::string rtPortEnv = getEnv("REALTIME_PORT", "");
        if (!rtPortEnv.empty()) {
            cfg.realtimePort = std::stoi(rtPortEnv);
        }
        cfg.databaseUrl = getEnv("DATABASE_URL", cfg.databaseUrl);
        cfg.redisUrl = getEnv("REDIS_URL", cfg.redisUrl);
        cfg.chromaUrl = getEnv("CHROMA_URL", cfg.chromaUrl);
        cfg.jwtSecret = getEnv("JWT_SECRET", cfg.jwtSecret);
        cfg.corsAllowedOrigins = getEnv("CORS_ALLOWED_ORIGINS", cfg.corsAllowedOrigins);
        cfg.aiProvider = getEnv("AI_PROVIDER", cfg.aiProvider);
        cfg.aiApiKey = getEnv("AI_API_KEY", cfg.aiApiKey);
        cfg.aiBaseUrl = getEnv("AI_BASE_URL", cfg.aiBaseUrl);
        cfg.aiDefaultModel = getEnv("AI_DEFAULT_MODEL", cfg.aiDefaultModel);

        return cfg;
    }

private:
    static std::string trim(const std::string& s) {
        size_t start = s.find_first_not_of(" \t\r\n\"'");
        if (start == std::string::npos) return "";
        size_t end = s.find_last_not_of(" \t\r\n\"'");
        return s.substr(start, end - start + 1);
    }
};

} // namespace aether::core
