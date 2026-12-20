#include <aether/ai/ai_engine.hpp>
#include <aether/auth/auth.hpp>
#include <aether/cache/cache.hpp>
#include <aether/core/config.hpp>
#include <aether/database/adapter.hpp>
#include <aether/events/event_bus.hpp>
#include <aether/flags/feature_flags.hpp>
#include <aether/http/http.hpp>
#include <aether/logging/logger.hpp>
#include <aether/metrics/metrics.hpp>
#include <aether/orm/orm.hpp>
#include <aether/queue/queue.hpp>
#include <aether/routing/router.hpp>
#include <aether/security/security.hpp>
#include <aether/storage/storage.hpp>
#include <aether/webhooks/webhooks.hpp>
#include <aether/websocket/websocket.hpp>
#include <aether/workflows/workflow_engine.hpp>

#include <analytics/analytics_module.hpp>
#include <api_keys/api_keys_module.hpp>
#include <billing/billing_module.hpp>
#include <chatbot/chatbot_module.hpp>
#include <graphql/graphql_module.hpp>
#include <notifications/notifications_module.hpp>
#include <projects/project_module.hpp>
#include <users/user_module.hpp>

#include <chrono>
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

    // Core platform services (v1 + v2)
    auth::TokenService tokenService(config.jwtSecret);
    security::AuditService auditService(logger);
    security::RateLimiter rateLimiter(config.rateLimitRpm);
    queue::JobQueue jobQueue;
    storage::ObjectStorageService storageService;
    events::EventBus eventBus;
    flags::FeatureFlagEngine flagEngine;
    workflows::WorkflowEngine workflowEngine;
    metrics::MetricsCollector metricsCollector;
    webhooks::WebhookDispatcher webhookDispatcher;

    // AI Engine setup with v2.0.0 tools
    ai::VectorStore vectorStore;
    ai::ToolRegistry toolRegistry;
    toolRegistry.registerTool({
        "platform_status",
        "Returns live AetherCore v2.0 C++ runtime and database status",
        "platform.read",
        false,
        [&config, &dbAdapter, &metricsCollector](const http::JsonValue&, const std::string&) {
            return http::JsonValue::object({
                {"status", "healthy"},
                {"runtime", "C++20"},
                {"version", config.version},
                {"database_driver", dbAdapter->driverName()},
                {"database_connected", dbAdapter->isConnected()},
                {"uptime_seconds", static_cast<int>(metricsCollector.uptimeSeconds())}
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
    toolRegistry.registerTool({
        "evaluate_feature_flag",
        "Evaluates a feature flag for the active tenant organization",
        "flags.read",
        false,
        [&flagEngine](const http::JsonValue& args, const std::string& orgId) {
            std::string key = args.at("key").asString("durable_workflows");
            return flagEngine.evaluate(key, orgId).toJson();
        }
    });
    toolRegistry.registerTool({
        "trigger_workflow",
        "Executes a durable multi-step AetherCore workflow pipeline",
        "workflows.run",
        false,
        [&workflowEngine, &metricsCollector](const http::JsonValue& args, const std::string& orgId) {
            std::string wfId = args.at("workflow_id").asString("wf_security_audit");
            auto run = workflowEngine.execute(wfId, orgId, args);
            metricsCollector.recordWorkflowRun();
            return run.toJson();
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

    // v2.0.0 Modules
    modules::api_keys::ApiKeyService apiKeyService(auditService);
    modules::api_keys::ApiKeyController apiKeyController(apiKeyService);
    modules::analytics::AnalyticsController analyticsController(config, metricsCollector, flagEngine, workflowEngine, webhookDispatcher);
    modules::graphql::GraphQLController graphqlController(config, projectService, flagEngine, workflowEngine, metricsCollector);

    // Router & middleware pipeline
    routing::Router router;
    router.use(security::corsMiddleware(config.corsAllowedOrigins));
    router.use([&metricsCollector](http::Request& req, http::Handler next) -> http::Response {
        auto start = std::chrono::steady_clock::now();
        http::Response res = next(req);
        auto end = std::chrono::steady_clock::now();
        double ms = std::chrono::duration<double, std::milli>(end - start).count();
        metricsCollector.recordRequest(req.path, res.statusCode, ms);
        return res;
    });
    router.use(security::requestLoggingMiddleware(logger));
    router.use(security::rateLimitMiddleware(rateLimiter));
    router.use(security::authMiddleware(tokenService));
    // v2.0.0 X-API-Key authentication middleware
    router.use([&apiKeyService](http::Request& req, http::Handler next) -> http::Response {
        if (!req.authenticated) {
            std::string apiKey = req.header("x-api-key");
            if (!apiKey.empty()) {
                auto verified = apiKeyService.verify(apiKey);
                if (verified) {
                    req.authenticated = true;
                    req.userId = verified->id;
                    req.userRole = "api_key";
                    req.organizationId = verified->organizationId;
                }
            }
        }
        return next(req);
    });

    // Health, Metrics & Platform Metadata
    router.get("/health", [&config](http::Request&) {
        return http::Response::rawJson(http::JsonValue::object({
            {"status", "healthy"},
            {"service", "aether-api"},
            {"version", config.version}
        }), 200);
    });

    router.get("/metrics", [&](http::Request& req) { return analyticsController.prometheusHandler(req); });

    router.get("/", [&config, &dbAdapter](http::Request& req) {
        return http::Response::ok(
            http::JsonValue::object({
                {"platform", config.appName},
                {"version", config.version},
                {"runtime", "C++20"},
                {"environment", config.env},
                {"database_driver", dbAdapter->driverName()},
                {"n_plus_one_prevention", config.preventNPlusOne},
                {"v2_features", http::JsonValue::array({
                    "feature_flags",
                    "durable_workflows",
                    "prometheus_metrics",
                    "signed_webhooks",
                    "scoped_api_keys",
                    "graphql_gateway"
                })},
                {"endpoints", http::JsonValue::array({
                    "/health",
                    "/metrics",
                    "/graphql",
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
                    "/api/v1/audit-logs",
                    "/api/v2/flags",
                    "/api/v2/flags/evaluate",
                    "/api/v2/workflows",
                    "/api/v2/workflows/run",
                    "/api/v2/webhooks",
                    "/api/v2/webhooks/test",
                    "/api/v2/api-keys",
                    "/api/v2/metrics",
                    "/api/v2/analytics"
                })}
            }),
            "AetherCore v2.0.0 AI-Native C++ Platform",
            req.requestId);
    });

    // =========================================================================
    // v1 Core Routes
    // =========================================================================
    router.post("/api/v1/auth/register", [&](http::Request& req) { return userController.registerHandler(req); });
    router.post("/api/v1/auth/login", [&](http::Request& req) { return userController.loginHandler(req); });
    router.get("/api/v1/users", [&](http::Request& req) { return userController.listHandler(req); });

    router.get("/api/v1/projects", [&](http::Request& req) { return projectController.listHandler(req); });
    router.post("/api/v1/projects", [&](http::Request& req) {
        auto res = projectController.createHandler(req);
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        webhookDispatcher.dispatch(orgId, "project.created", req.json());
        return res;
    });

    router.get("/api/v1/agents", [&](http::Request& req) { return chatController.listAgentsHandler(req); });
    router.post("/api/v1/knowledge-bases", [&](http::Request& req) { return chatController.ingestKnowledgeHandler(req); });
    router.post("/api/v1/chat", [&](http::Request& req) {
        try {
            auto res = chatController.chatHandler(req);
            metricsCollector.recordAiTokens(24, 38);
            return res;
        } catch (const core::ForbiddenException&) {
            metricsCollector.recordPromptBlocked();
            throw;
        }
    });
    router.get("/api/v1/chat/history", [&](http::Request& req) { return chatController.historyHandler(req); });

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
            http::JsonValue::object({{"id", meta.id}, {"storage_key", meta.storageKey}, {"checksum", meta.checksum}}),
            "File metadata registered",
            req.requestId);
    });

    router.get("/api/v1/jobs", [&](http::Request& req) {
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        http::JsonValue arr = http::JsonValue::array();
        for (const auto& j : jobQueue.listForOrg(orgId)) {
            arr.push_back(http::JsonValue::object({
                {"job_id", j.id}, {"type", j.type}, {"status", j.status}, {"created_at", j.createdAt}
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

    // =========================================================================
    // v2.0.0 Enterprise Routes (Flags, Workflows, Webhooks, API Keys, Analytics, GraphQL)
    // =========================================================================
    router.get("/api/v2/flags", [&](http::Request& req) {
        http::JsonValue arr = http::JsonValue::array();
        for (const auto& f : flagEngine.list()) arr.push_back(f.toJson());
        return http::Response::ok(arr, "Feature flags retrieved", req.requestId);
    });

    router.post("/api/v2/flags", [&](http::Request& req) {
        auto body = req.json();
        std::string key = body.at("key").asString();
        if (key.empty()) throw core::ValidationException("Field 'key' is required.");
        auto updated = flagEngine.upsert(
            key,
            body.at("description").asString("Custom feature flag"),
            body.at("enabled").asBool(true),
            body.at("rollout_percentage").asInt(100));
        auditService.record("flag.upserted", req.authenticated ? req.userId : "usr_demo",
                            req.authenticated ? req.organizationId : "org_aether_demo", key);
        return http::Response::ok(updated.toJson(), "Feature flag saved", req.requestId);
    });

    router.post("/api/v2/flags/evaluate", [&](http::Request& req) {
        auto body = req.json();
        std::string orgId = body.at("organization_id").asString(req.authenticated ? req.organizationId : "org_aether_demo");
        auto eval = flagEngine.evaluate(body.at("key").asString(), orgId, body.at("subject_id").asString());
        return http::Response::ok(eval.toJson(), "Feature flag evaluated", req.requestId);
    });

    router.get("/api/v2/workflows", [&](http::Request& req) {
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        return http::Response::ok(
            http::JsonValue::object({
                {"definitions", workflowEngine.listDefinitions()},
                {"recent_runs", workflowEngine.recentRuns(orgId)}
            }),
            "Workflows retrieved",
            req.requestId);
    });

    router.post("/api/v2/workflows/run", [&](http::Request& req) {
        auto body = req.json();
        std::string wfId = body.at("workflow_id").asString("wf_rag_ingest");
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        auto run = workflowEngine.execute(wfId, orgId, body.at("input"));
        metricsCollector.recordWorkflowRun();
        auditService.record("workflow.executed", req.authenticated ? req.userId : "usr_demo", orgId, wfId + ":" + run.runId);
        webhookDispatcher.dispatch(orgId, "workflow.completed", run.toJson());
        return http::Response::ok(run.toJson(), "Workflow executed", req.requestId);
    });

    router.get("/api/v2/webhooks", [&](http::Request& req) {
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        return http::Response::ok(
            http::JsonValue::object({
                {"endpoints", webhookDispatcher.listEndpoints(orgId)},
                {"deliveries", webhookDispatcher.recentDeliveries()}
            }),
            "Webhooks retrieved",
            req.requestId);
    });

    router.post("/api/v2/webhooks", [&](http::Request& req) {
        auto body = req.json();
        std::string url = body.at("url").asString();
        if (url.empty()) throw core::ValidationException("Field 'url' is required.");
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        auto ep = webhookDispatcher.registerEndpoint(orgId, url, body.at("event_topic").asString("*"));
        return http::Response::created(ep.toJson(), "Webhook endpoint registered", req.requestId);
    });

    router.post("/api/v2/webhooks/test", [&](http::Request& req) {
        auto body = req.json();
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        std::string topic = body.at("event_topic").asString("workflow.completed");
        auto deliveries = webhookDispatcher.dispatch(orgId, topic, http::JsonValue::object({{"test", true}, {"version", "2.0.0"}}));
        http::JsonValue arr = http::JsonValue::array();
        for (const auto& d : deliveries) arr.push_back(d.toJson());
        return http::Response::ok(arr, "Test webhook dispatched", req.requestId);
    });

    router.get("/api/v2/api-keys", [&](http::Request& req) { return apiKeyController.listHandler(req); });
    router.post("/api/v2/api-keys", [&](http::Request& req) { return apiKeyController.createHandler(req); });
    router.del("/api/v2/api-keys/:id", [&](http::Request& req) { return apiKeyController.revokeHandler(req); });

    router.get("/api/v2/metrics", [&](http::Request& req) { return analyticsController.jsonMetricsHandler(req); });
    router.get("/api/v2/analytics", [&](http::Request& req) { return analyticsController.analyticsSummaryHandler(req); });
    router.post("/graphql", [&](http::Request& req) { return graphqlController.executeHandler(req); });

    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);

    gServer = std::make_unique<http::HttpServer>(config.host, config.port, logger);
    gServer->setHandler([&](http::Request& req) {
        auto res = router.dispatch(req);
        queryGuard.clearRequest(req.requestId);
        return res;
    });

    auditService.record("system.startup", "system", "org_aether_demo",
                        "AetherCore v2.0.0 listening on " + config.host + ":" + std::to_string(config.port));
    return gServer->start() ? 0 : 1;
}
