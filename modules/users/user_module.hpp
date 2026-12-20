#pragma once

#include <aether/auth/auth.hpp>
#include <aether/core/config.hpp>
#include <aether/http/http.hpp>
#include <aether/logging/logger.hpp>
#include <aether/security/security.hpp>

#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace aether::modules::users {

struct User {
    std::string id;
    std::string email;
    std::string name;
    std::string passwordHash;
    std::string role = "developer";
    std::string organizationId = "org_aether_demo";
    std::string status = "active";
    std::string createdAt;

    http::JsonValue toJson() const {
        return http::JsonValue::object({
            {"id", id},
            {"email", email},
            {"name", name},
            {"role", role},
            {"organization_id", organizationId},
            {"status", status},
            {"created_at", createdAt}
        });
    }
};

struct CreateUserDTO {
    std::string email;
    std::string name;
    std::string password;
    std::string role = "developer";
    std::string organizationId = "org_aether_demo";
};

class UserRepository {
public:
    UserRepository() {
        // Seed default demo administrator account
        User admin;
        admin.id = "usr_1";
        admin.email = "admin@aethercore.dev";
        admin.name = "Aether Admin";
        admin.passwordHash = auth::CryptoUtil::hashPassword("aether123");
        admin.role = "owner";
        admin.organizationId = "org_aether_demo";
        admin.createdAt = logging::isoTimestamp();
        users_.push_back(std::move(admin));
    }

    bool existsByEmail(const std::string& email) const {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& u : users_) {
            if (u.email == email) return true;
        }
        return false;
    }

    std::optional<User> findByEmail(const std::string& email) const {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& u : users_) {
            if (u.email == email) return u;
        }
        return std::nullopt;
    }

    std::vector<User> findByOrganization(const std::string& orgId) const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<User> out;
        for (const auto& u : users_) {
            if (orgId.empty() || u.organizationId == orgId) out.push_back(u);
        }
        return out;
    }

    User create(const CreateUserDTO& data) {
        std::lock_guard<std::mutex> lock(mutex_);
        User u;
        u.id = "usr_" + std::to_string(users_.size() + 1);
        u.email = data.email;
        u.name = data.name;
        u.passwordHash = auth::CryptoUtil::hashPassword(data.password);
        u.role = data.role;
        u.organizationId = data.organizationId;
        u.createdAt = logging::isoTimestamp();
        users_.push_back(u);
        return u;
    }

private:
    mutable std::mutex mutex_;
    std::vector<User> users_;
};

class UserService {
public:
    UserService(UserRepository& repo,
                auth::TokenService& tokens,
                security::AuditService& audit)
        : repo_(repo), tokens_(tokens), audit_(audit) {}

    std::pair<User, std::string> registerUser(const CreateUserDTO& data) {
        if (data.email.find('@') == std::string::npos || data.password.size() < 6) {
            throw core::ValidationException("Valid email and password (min 6 chars) are required.");
        }
        if (repo_.existsByEmail(data.email)) {
            throw core::DuplicateResourceException("A user with this email already exists.");
        }
        User user = repo_.create(data);
        audit_.record("user.created", user.id, user.organizationId, user.email);

        auth::AuthUser authUser{user.id, user.email, user.name, user.role, user.organizationId, {"project.write"}};
        return {user, tokens_.sign(authUser)};
    }

    std::pair<User, std::string> login(const std::string& email, const std::string& password) {
        auto found = repo_.findByEmail(email);
        if (!found || !auth::CryptoUtil::verifyPassword(password, found->passwordHash)) {
            throw core::UnauthorizedException("Invalid email or password.");
        }
        audit_.record("user.login", found->id, found->organizationId, found->email);
        auth::AuthUser authUser{found->id, found->email, found->name, found->role, found->organizationId, {"project.write"}};
        return {*found, tokens_.sign(authUser)};
    }

    std::vector<User> listUsers(const std::string& orgId) const {
        return repo_.findByOrganization(orgId);
    }

private:
    UserRepository& repo_;
    auth::TokenService& tokens_;
    security::AuditService& audit_;
};

class UserController {
public:
    explicit UserController(UserService& service) : service_(service) {}

    http::Response registerHandler(http::Request& req) {
        auto body = req.json();
        CreateUserDTO dto;
        dto.email = body.at("email").asString();
        dto.name = body.at("name").asString("New User");
        dto.password = body.at("password").asString();
        dto.role = body.at("role").asString("developer");
        dto.organizationId = body.at("organization_id").asString("org_aether_demo");

        auto [user, token] = service_.registerUser(dto);
        return http::Response::created(
            http::JsonValue::object({{"user", user.toJson()}, {"token", token}}),
            "User registered successfully",
            req.requestId);
    }

    http::Response loginHandler(http::Request& req) {
        auto body = req.json();
        auto [user, token] = service_.login(body.at("email").asString(), body.at("password").asString());
        return http::Response::ok(
            http::JsonValue::object({{"user", user.toJson()}, {"token", token}}),
            "Authenticated successfully",
            req.requestId);
    }

    http::Response listHandler(http::Request& req) {
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        auto users = service_.listUsers(orgId);
        http::JsonValue arr = http::JsonValue::array();
        for (const auto& u : users) arr.push_back(u.toJson());
        return http::Response::ok(arr, "Users retrieved", req.requestId);
    }

private:
    UserService& service_;
};

} // namespace aether::modules::users
