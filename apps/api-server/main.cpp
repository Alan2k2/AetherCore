#include <aether/ai/ai_engine.hpp>
#include <aether/auth/auth.hpp>
#include <aether/cache/cache.hpp>
#include <aether/core/config.hpp>
#include <aether/database/adapter.hpp>
#include <aether/events/event_bus.hpp>
#include <aether/http/http.hpp>
#include <aether/logging/logger.hpp>
#include <aether/orm/orm.hpp>
#include <aether/queue/queue.hpp>
#include <aether/routing/router.hpp>
#include <aether/security/security.hpp>
#include <aether/storage/storage.hpp>
#include <aether/websocket/websocket.hpp>

#include <billing/billing_module.hpp>
#include <chatbot/chatbot_module.hpp>
#include <notifications/notifications_module.hpp>
#include <projects/project_module.hpp>
#include <users/user_module.hpp>

#include <csignal>
#include <memory>

namespace {
std::unique_ptr<aether::http::HttpServer> gServer;
void handleSignal(int) {
    if (gServer) gServer->stop();
}
} // namespace

int main() {
    using namespace aether;

    auto config = core::Config::load("aether.config");
    logging::Logger logger("aether-api");

    // Initialize database adapter & ORM N+1 query guard
    auto dbAdapter = database::createAdapter(config.databaseDriver);
    dbAdapter->connect(config.databaseUrl.empty() ? "postgresql://localhost:5432/aethercore" : config.databaseUrl);
    orm::QueryGuard queryGuard(config.dbStrictMode, config.preventNPlusOne, config.slowQueryThresholdMs, logger);

    // Core platform services
    auth::TokenService tokenService(config.jwtSecret);
    security::AuditService auditService(logger);
    security::RateLimiter rateLimiter(config.rateLimitRpm);
    queue::JobQueue jobQueue;
    storage::ObjectStorageService storageService;
    events::EventBus eventBus;

    // AI Engine setup
    ai::VectorStore vectorStore;
    ai::ToolRegistry toolRegistry;
    toolRegistry.registerTool({
        "platform_status",
        "Returns live AetherCore C++ runtime and database status",
        "platform.read",
        false,
        [&config, &dbAdapter](const http::JsonValue&, const std::string&) {
            return http::JsonValue::object({
                {"status", "healthy"},
                {"runtime", "C++20"},
                {"version", config.version},
                {"database_driver", dbAdapter->driverName()},
                {"database_connected", dbAdapter->isConnected()}
            });
        }
    });
    toolRegistry.registerTool({
        "create_support_ticket",
        "Queues a support ticket creation job in the AetherCore worker queue",
        "support.write",
        false,
        [&jobQueue](const http::JsonValue& args, const std::string& orgId) {
            auto job = jobQueue.enqueue("support.create_ticket", orgId, args);
            return http::JsonValue::object({{"job_id", job.id}, {"status", job.status}});
        }
    });

    ai::ModelGateway aiGateway(config, vectorStore, toolRegistry, auditService);

    // Domain modules (Controller -> Service -> Repository)
    modules::users::UserRepository userRepo;
    modules::users::UserService userService(userRepo, tokenService, auditService);
    modules::users::UserController userController(userService);

    modules::projects::ProjectRepository projectRepo;
    modules::projects::ProjectService projectService(projectRepo, auditService);
    modules::projects::ProjectController projectController(projectService);

    modules::chatbot::ChatController chatController(aiGateway, vectorStore, toolRegistry, jobQueue);
    modules::billing::BillingController billingController;
    modules::notifications::NotificationController notificationController;

    // Router & middleware pipeline
    routing::Router router;
    router.use(security::corsMiddleware(config.corsAllowedOrigins));
    router.use(security::requestLoggingMiddleware(logger));
    router.use(security::rateLimitMiddleware(rateLimiter));
    router.use(security::authMiddleware(tokenService));

    // Health & platform metadata (Render checks GET /health)
    router.get("/health", [&config](http::Request&) {
        return http::Response::rawJson(http::JsonValue::object({
            {"status", "healthy"},
            {"service", "aether-api"},
            {"version", config.version}
        }), 200);
    });

    router.get("/", [&config, &dbAdapter](http::Request& req) {
        return http::Response::ok(
            http::JsonValue::object({
                {"platform", config.appName},
                {"version", config.version},
                {"runtime", "C++20"},
                {"environment", config.env},
                {"database_driver", dbAdapter->driverName()},
                {"n_plus_one_prevention", config.preventNPlusOne},
                {"endpoints", http::JsonValue::array({
                    "/health",
                    "/api/v1/auth/register",
                    "/api/v1/auth/login",
                    "/api/v1/users",
                    "/api/v1/projects",
                    "/api/v1/agents",
                    "/api/v1/knowledge-bases",
                    "/api/v1/chat",
                    "/api/v1/files",
                    "/api/v1/notifications",
                    "/api/v1/billing",
                    "/api/v1/jobs",
                    "/api/v1/audit-logs"
                })}
            }),
            "AetherCore AI-Native C++ Platform",
            req.requestId);
    });

    // Auth & Users
    router.post("/api/v1/auth/register", [&](http::Request& req) { return userController.registerHandler(req); });
    router.post("/api/v1/auth/login", [&](http::Request& req) { return userController.loginHandler(req); });
    router.get("/api/v1/users", [&](http::Request& req) { return userController.listHandler(req); });

    // Projects (Multi-Tenant)
    router.get("/api/v1/projects", [&](http::Request& req) { return projectController.listHandler(req); });
    router.post("/api/v1/projects", [&](http::Request& req) { return projectController.createHandler(req); });

    // AI Engine: Agents, Knowledge Base RAG, Chat
    router.get("/api/v1/agents", [&](http::Request& req) { return chatController.listAgentsHandler(req); });
    router.post("/api/v1/knowledge-bases", [&](http::Request& req) { return chatController.ingestKnowledgeHandler(req); });
    router.post("/api/v1/chat", [&](http::Request& req) { return chatController.chatHandler(req); });
    router.get("/api/v1/chat/history", [&](http::Request& req) { return chatController.historyHandler(req); });

    // Files (Object Storage Metadata)
    router.get("/api/v1/files", [&](http::Request& req) {
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        http::JsonValue arr = http::JsonValue::array();
        for (const auto& f : storageService.listForOrg(orgId)) {
            arr.push_back(http::JsonValue::object({
                {"id", f.id},
                {"original_name", f.originalName},
                {"storage_key", f.storageKey},
                {"mime_type", f.mimeType},
                {"file_size", static_cast<int>(f.fileSize)},
                {"checksum", f.checksum},
                {"created_at", f.createdAt}
            }));
        }
        return http::Response::ok(arr, "Files retrieved", req.requestId);
    });

    router.post("/api/v1/files", [&](http::Request& req) {
        auto body = req.json();
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        std::string ownerId = req.authenticated ? req.userId : "usr_demo";
        auto meta = storageService.registerUpload(
            orgId, ownerId,
            body.at("original_name").asString("document.txt"),
            body.at("mime_type").asString("text/plain"),
            body.at("content").asString());
        return http::Response::created(
            http::JsonValue::object({
                {"id", meta.id},
                {"storage_key", meta.storageKey},
                {"checksum", meta.checksum}
            }),
            "File metadata registered",
            req.requestId);
    });

    // Background Jobs
    router.get("/api/v1/jobs", [&](http::Request& req) {
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        http::JsonValue arr = http::JsonValue::array();
        for (const auto& j : jobQueue.listForOrg(orgId)) {
            arr.push_back(http::JsonValue::object({
                {"job_id", j.id},
                {"type", j.type},
                {"status", j.status},
                {"created_at", j.createdAt}
            }));
        }
        return http::Response::ok(arr, "Jobs retrieved", req.requestId);
    });

    router.post("/api/v1/jobs", [&](http::Request& req) {
        auto body = req.json();
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        auto job = jobQueue.enqueue(body.at("type").asString("report.generate"), orgId, body.at("payload"));
        return http::Response::accepted(
            http::JsonValue::object({{"job_id", job.id}, {"status", job.status}}),
            "Background job queued",
            req.requestId);
    });

    // Notifications, Billing & Audit Logs
    router.get("/api/v1/notifications", [&](http::Request& req) { return notificationController.listHandler(req); });
    router.get("/api/v1/billing", [&](http::Request& req) { return billingController.summaryHandler(req); });
    router.get("/api/v1/audit-logs", [&](http::Request& req) {
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        http::JsonValue arr = http::JsonValue::array();
        for (const auto& ev : auditService.recent(orgId)) {
            arr.push_back(http::JsonValue::object({
                {"id", ev.id},
                {"timestamp", ev.timestamp},
                {"action", ev.action},
                {"actor_id", ev.actorId},
                {"organization_id", ev.organizationId},
                {"details", ev.details}
            }));
        }
        return http::Response::ok(arr, "Audit logs retrieved", req.requestId);
    });

    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);

    gServer = std::make_unique<http::HttpServer>(config.host, config.port, logger);
    gServer->setHandler([&](http::Request& req) {
        auto res = router.dispatch(req);
        queryGuard.clearRequest(req.requestId);
        return res;
    });

    auditService.record("system.startup", "system", "org_aether_demo",
                        "Listening on " + config.host + ":" + std::to_string(config.port));
    return gServer->start() ? 0 : 1;
}
