#pragma once

#include <aether/auth/auth.hpp>
#include <aether/core/config.hpp>
#include <aether/http/http.hpp>
#include <aether/logging/logger.hpp>
#include <aether/security/security.hpp>

#include <atomic>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace aether::modules::api_keys {

struct ApiKeyRecord {
    std::string id;
    std::string name;
    std::string organizationId;
    std::string prefix;
    std::string keyHash;
    std::vector<std::string> scopes;
    bool revoked = false;
    std::string createdAt;

    http::JsonValue toJson() const {
        http::JsonValue scopeArr = http::JsonValue::array();
        for (const auto& s : scopes) scopeArr.push_back(s);
        return http::JsonValue::object({
            {"id", id},
            {"name", name},
            {"organization_id", organizationId},
            {"prefix", prefix},
            {"scopes", scopeArr},
            {"revoked", revoked},
            {"created_at", createdAt}
        });
    }
};

class ApiKeyService {
public:
    explicit ApiKeyService(security::AuditService& audit) : audit_(audit) {
        create("Default Production Key", "org_aether_demo", "usr_1",
               {"projects:read", "projects:write", "ai:chat", "workflows:run"});
    }

    std::pair<ApiKeyRecord, std::string> create(const std::string& name,
                                                const std::string& orgId,
                                                const std::string& actorId,
                                                const std::vector<std::string>& scopes) {
        if (name.size() < 2) {
            throw core::ValidationException("API key name must be at least 2 characters.");
        }
        std::lock_guard<std::mutex> lock(mutex_);
        uint64_t seq = nextId_.fetch_add(1);
        std::string rawSecret = "aeth_live_" + auth::CryptoUtil::fnv1aHex(name + ":" + std::to_string(seq) + ":" + logging::isoTimestamp()).substr(0, 24);

        ApiKeyRecord rec;
        rec.id = "key_" + std::to_string(seq);
        rec.name = name;
        rec.organizationId = orgId;
        rec.prefix = rawSecret.substr(0, 14) + "...";
        rec.keyHash = auth::CryptoUtil::fnv1aHex(rawSecret);
        rec.scopes = scopes.empty() ? std::vector<std::string>{"projects:read", "ai:chat"} : scopes;
        rec.createdAt = logging::isoTimestamp();

        keys_.push_back(rec);
        audit_.record("apikey.created", actorId, orgId, rec.id + ":" + rec.name);
        return {rec, rawSecret};
    }

    bool revoke(const std::string& id, const std::string& orgId, const std::string& actorId) {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& k : keys_) {
            if (k.id == id && k.organizationId == orgId) {
                k.revoked = true;
                audit_.record("apikey.revoked", actorId, orgId, k.id);
                return true;
            }
        }
        return false;
    }

    std::optional<ApiKeyRecord> verify(const std::string& rawKey) const {
        std::string hash = auth::CryptoUtil::fnv1aHex(rawKey);
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& k : keys_) {
            if (!k.revoked && k.keyHash == hash) return k;
        }
        return std::nullopt;
    }

    std::vector<ApiKeyRecord> listForOrg(const std::string& orgId) const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<ApiKeyRecord> out;
        for (const auto& k : keys_) {
            if (k.organizationId == orgId) out.push_back(k);
        }
        return out;
    }

private:
    security::AuditService& audit_;
    mutable std::mutex mutex_;
    std::atomic<uint64_t> nextId_{1};
    std::vector<ApiKeyRecord> keys_;
};

class ApiKeyController {
public:
    explicit ApiKeyController(ApiKeyService& service) : service_(service) {}

    http::Response listHandler(http::Request& req) const {
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        http::JsonValue arr = http::JsonValue::array();
        for (const auto& k : service_.listForOrg(orgId)) arr.push_back(k.toJson());
        return http::Response::ok(arr, "API keys retrieved", req.requestId);
    }

    http::Response createHandler(http::Request& req) {
        auto body = req.json();
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        std::string actorId = req.authenticated ? req.userId : "usr_demo";

        std::vector<std::string> scopes;
        if (body.at("scopes").isArray()) {
            for (const auto& item : body.at("scopes").asArray()) {
                scopes.push_back(item.asString());
            }
        }

        auto [rec, plaintext] = service_.create(body.at("name").asString(), orgId, actorId, scopes);
        return http::Response::created(
            http::JsonValue::object({
                {"api_key", rec.toJson()},
                {"secret_once", plaintext}
            }),
            "API key created — copy secret_once now, it will not be shown again",
            req.requestId);
    }

    http::Response revokeHandler(http::Request& req) {
        std::string id = req.params.count("id") ? req.params["id"] : "";
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        std::string actorId = req.authenticated ? req.userId : "usr_demo";
        if (!service_.revoke(id, orgId, actorId)) {
            throw core::NotFoundException("API key not found: " + id);
        }
        return http::Response::ok(
            http::JsonValue::object({{"id", id}, {"revoked", true}}),
            "API key revoked",
            req.requestId);
    }

private:
    ApiKeyService& service_;
};

} // namespace aether::modules::api_keys
