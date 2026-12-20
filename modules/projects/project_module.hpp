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

namespace aether::modules::projects {

struct Project {
    std::string id;
    std::string name;
    std::string description;
    std::string environment = "production";
    std::string runtime = "cpp20-aether";
    std::string status = "healthy";
    std::string organizationId;
    std::string apiKeyPrefix;
    std::string createdAt;

    http::JsonValue toJson() const {
        return http::JsonValue::object({
            {"id", id},
            {"name", name},
            {"description", description},
            {"environment", environment},
            {"runtime", runtime},
            {"status", status},
            {"organization_id", organizationId},
            {"api_key_prefix", apiKeyPrefix},
            {"created_at", createdAt}
        });
    }
};

class ProjectRepository {
public:
    ProjectRepository() {
        projects_.push_back(Project{
            "prj_1",
            "aether-core-api",
            "Primary C++20 API Gateway & Multi-Tenant Runtime",
            "production",
            "cpp20-aether",
            "healthy",
            "org_aether_demo",
            "aeth_live_9f8a",
            logging::isoTimestamp()
        });
        projects_.push_back(Project{
            "prj_2",
            "aether-rag-support",
            "Customer Support AI Agent with Vector RAG & Tool Policy",
            "production",
            "cpp20-ai-engine",
            "healthy",
            "org_aether_demo",
            "aeth_live_3c21",
            logging::isoTimestamp()
        });
    }

    std::vector<Project> findByOrganization(const std::string& orgId) const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Project> out;
        for (const auto& p : projects_) {
            if (p.organizationId == orgId) out.push_back(p);
        }
        return out;
    }

    std::optional<Project> findById(const std::string& id, const std::string& orgId) const {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& p : projects_) {
            if (p.id == id && p.organizationId == orgId) return p;
        }
        return std::nullopt;
    }

    Project create(const std::string& name,
                   const std::string& description,
                   const std::string& environment,
                   const std::string& orgId) {
        std::lock_guard<std::mutex> lock(mutex_);
        Project p;
        p.id = "prj_" + std::to_string(projects_.size() + 1);
        p.name = name;
        p.description = description;
        p.environment = environment.empty() ? "production" : environment;
        p.organizationId = orgId;
        p.apiKeyPrefix = "aeth_live_" + auth::CryptoUtil::fnv1aHex(p.id + name).substr(0, 6);
        p.createdAt = logging::isoTimestamp();
        projects_.push_back(p);
        return p;
    }

private:
    mutable std::mutex mutex_;
    std::vector<Project> projects_;
};

class ProjectService {
public:
    ProjectService(ProjectRepository& repo, security::AuditService& audit)
        : repo_(repo), audit_(audit) {}

    std::vector<Project> list(const std::string& orgId) const {
        return repo_.findByOrganization(orgId);
    }

    Project create(const std::string& name,
                   const std::string& description,
                   const std::string& env,
                   const std::string& orgId,
                   const std::string& actorId) {
        if (name.size() < 2) {
            throw core::ValidationException("Project name must be at least 2 characters.");
        }
        Project p = repo_.create(name, description, env, orgId);
        audit_.record("project.created", actorId, orgId, p.id + ":" + p.name);
        return p;
    }

private:
    ProjectRepository& repo_;
    security::AuditService& audit_;
};

class ProjectController {
public:
    explicit ProjectController(ProjectService& service) : service_(service) {}

    http::Response listHandler(http::Request& req) {
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        auto items = service_.list(orgId);
        http::JsonValue arr = http::JsonValue::array();
        for (const auto& p : items) arr.push_back(p.toJson());
        return http::Response::ok(arr, "Projects retrieved", req.requestId);
    }

    http::Response createHandler(http::Request& req) {
        auto body = req.json();
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        std::string actorId = req.authenticated ? req.userId : "usr_demo";

        Project p = service_.create(
            body.at("name").asString(),
            body.at("description").asString("AetherCore managed service"),
            body.at("environment").asString("production"),
            orgId,
            actorId);
        return http::Response::created(p.toJson(), "Project created", req.requestId);
    }

private:
    ProjectService& service_;
};

} // namespace aether::modules::projects
