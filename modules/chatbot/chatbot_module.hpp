#pragma once

#include <aether/ai/ai_engine.hpp>
#include <aether/http/http.hpp>
#include <aether/logging/logger.hpp>
#include <aether/queue/queue.hpp>

#include <mutex>
#include <string>
#include <vector>

namespace aether::modules::chatbot {

struct ChatMessageRecord {
    std::string id;
    std::string organizationId;
    std::string role;
    std::string content;
    std::string model;
    std::string timestamp;

    http::JsonValue toJson() const {
        return http::JsonValue::object({
            {"id", id},
            {"role", role},
            {"content", content},
            {"model", model},
            {"timestamp", timestamp}
        });
    }
};

class ChatController {
public:
    ChatController(ai::ModelGateway& gateway,
                   ai::VectorStore& vectorStore,
                   ai::ToolRegistry& tools,
                   queue::JobQueue& jobQueue)
        : gateway_(gateway), vectorStore_(vectorStore), tools_(tools), jobQueue_(jobQueue) {
        // Seed initial platform knowledge base for RAG
        vectorStore_.upsert(
            "org_aether_demo",
            "docs/architecture.md",
            "AetherCore is an AI-native C++20 application platform. The C++ backend runs on Render listening on 0.0.0.0:$PORT with /health checks, while the Next.js dashboard runs on Vercel. It prevents N+1 queries automatically via eager loading and isolates tenants with organization_id.");
        vectorStore_.upsert(
            "org_aether_demo",
            "docs/security.md",
            "AetherCore enforces HTTPS, strict CORS, rate limiting, JWT authentication, RBAC/PBAC policies, prepared SQL statements, AI prompt-injection detection, and full audit logging for every AI tool call.");
    }

    http::Response chatHandler(http::Request& req) {
        auto body = req.json();
        std::string message = body.at("message").asString();
        std::string model = body.at("model").asString();
        if (message.empty()) {
            throw core::ValidationException("Field 'message' is required.");
        }

        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        std::string actorId = req.authenticated ? req.userId : "usr_demo";

        auto result = gateway_.generate(orgId, actorId, message, model);

        {
            std::lock_guard<std::mutex> lock(mutex_);
            history_.push_back({"msg_" + std::to_string(history_.size() + 1), orgId, "user", message, result.model, logging::isoTimestamp()});
            history_.push_back({"msg_" + std::to_string(history_.size() + 1), orgId, "assistant", result.reply, result.model, logging::isoTimestamp()});
        }

        http::JsonValue sources = http::JsonValue::array();
        for (const auto& s : result.sources) sources.push_back(s);

        http::JsonValue toolsUsed = http::JsonValue::array();
        for (const auto& t : result.toolsUsed) toolsUsed.push_back(t);

        return http::Response::ok(
            http::JsonValue::object({
                {"reply", result.reply},
                {"model", result.model},
                {"sources", sources},
                {"tools_used", toolsUsed},
                {"usage", http::JsonValue::object({
                    {"prompt_tokens", result.promptTokens},
                    {"completion_tokens", result.completionTokens}
                })}
            }),
            "AI response generated",
            req.requestId);
    }

    http::Response historyHandler(http::Request& req) {
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        std::lock_guard<std::mutex> lock(mutex_);
        http::JsonValue arr = http::JsonValue::array();
        for (const auto& m : history_) {
            if (m.organizationId == orgId) arr.push_back(m.toJson());
        }
        return http::Response::ok(arr, "Conversation history retrieved", req.requestId);
    }

    http::Response listAgentsHandler(http::Request& req) {
        http::JsonValue toolArr = http::JsonValue::array();
        for (const auto& t : tools_.listNames()) toolArr.push_back(t);

        http::JsonValue agents = http::JsonValue::array({
            http::JsonValue::object({
                {"id", "agt_support"},
                {"name", "Support Copilot"},
                {"model", "gpt-4o-mini"},
                {"rag_enabled", true},
                {"status", "active"},
                {"tools", toolArr}
            }),
            http::JsonValue::object({
                {"id", "agt_ops"},
                {"name", "Platform SRE Agent"},
                {"model", "gpt-4o-mini"},
                {"rag_enabled", true},
                {"status", "active"},
                {"tools", http::JsonValue::array({"platform_status"})}
            })
        });
        return http::Response::ok(agents, "Agents retrieved", req.requestId);
    }

    http::Response ingestKnowledgeHandler(http::Request& req) {
        auto body = req.json();
        std::string source = body.at("source").asString("uploaded-doc.md");
        std::string content = body.at("content").asString();
        if (content.empty()) {
            throw core::ValidationException("Field 'content' is required.");
        }
        std::string orgId = req.authenticated ? req.organizationId : "org_aether_demo";
        vectorStore_.upsert(orgId, source, content);
        auto job = jobQueue_.enqueue("rag.embed_document", orgId,
                                     http::JsonValue::object({{"source", source}, {"bytes", static_cast<int>(content.size())}}));
        return http::Response::accepted(
            http::JsonValue::object({
                {"job_id", job.id},
                {"status", job.status},
                {"indexed_chunks", static_cast<int>(vectorStore_.countForOrg(orgId))}
            }),
            "Document indexed and embedding job queued",
            req.requestId);
    }

private:
    ai::ModelGateway& gateway_;
    ai::VectorStore& vectorStore_;
    ai::ToolRegistry& tools_;
    queue::JobQueue& jobQueue_;
    mutable std::mutex mutex_;
    std::vector<ChatMessageRecord> history_;
};

} // namespace aether::modules::chatbot
