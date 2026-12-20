#pragma once

#include <aether/core/config.hpp>
#include <aether/http/json.hpp>
#include <aether/security/security.hpp>

#include <algorithm>
#include <functional>
#include <mutex>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace aether::ai {

struct DocumentChunk {
    std::string id;
    std::string organizationId;
    std::string source;
    std::string content;
};

struct ToolDefinition {
    std::string name;
    std::string description;
    std::string requiredPermission;
    bool requiresHumanApproval = false;
    std::function<http::JsonValue(const http::JsonValue& args, const std::string& orgId)> execute;
};

struct ChatResponse {
    std::string model;
    std::string reply;
    std::vector<std::string> sources;
    std::vector<std::string> toolsUsed;
    int promptTokens = 0;
    int completionTokens = 0;
};

class VectorStore {
public:
    void upsert(const std::string& orgId, const std::string& source, const std::string& text) {
        std::lock_guard<std::mutex> lock(mutex_);
        // Split document into chunks of ~280 chars
        const size_t chunkSize = 280;
        for (size_t i = 0; i < text.size(); i += chunkSize) {
            DocumentChunk chunk{
                "chk_" + std::to_string(chunks_.size() + 1),
                orgId,
                source,
                text.substr(i, chunkSize)
            };
            chunks_.push_back(std::move(chunk));
        }
    }

    std::vector<DocumentChunk> search(const std::string& orgId, const std::string& query, size_t topK = 3) const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<std::pair<int, DocumentChunk>> scored;
        std::string lowerQ = toLower(query);

        std::istringstream iss(lowerQ);
        std::vector<std::string> terms;
        std::string word;
        while (iss >> word) {
            if (word.size() >= 3) terms.push_back(word);
        }

        for (const auto& chunk : chunks_) {
            if (chunk.organizationId != orgId) continue;
            std::string lowerC = toLower(chunk.content);
            int score = 0;
            for (const auto& t : terms) {
                if (lowerC.find(t) != std::string::npos) score += 1;
            }
            if (score > 0) scored.push_back({score, chunk});
        }

        std::sort(scored.begin(), scored.end(),
                  [](const auto& a, const auto& b) { return a.first > b.first; });

        std::vector<DocumentChunk> result;
        for (size_t i = 0; i < std::min(topK, scored.size()); ++i) {
            result.push_back(scored[i].second);
        }
        return result;
    }

    size_t countForOrg(const std::string& orgId) const {
        std::lock_guard<std::mutex> lock(mutex_);
        size_t c = 0;
        for (const auto& chunk : chunks_) {
            if (chunk.organizationId == orgId) ++c;
        }
        return c;
    }

private:
    static std::string toLower(std::string s) {
        std::transform(s.begin(), s.end(), s.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }
    mutable std::mutex mutex_;
    std::vector<DocumentChunk> chunks_;
};

class ToolRegistry {
public:
    void registerTool(ToolDefinition tool) {
        tools_[tool.name] = std::move(tool);
    }

    bool hasTool(const std::string& name) const {
        return tools_.find(name) != tools_.end();
    }

    const ToolDefinition& get(const std::string& name) const {
        return tools_.at(name);
    }

    std::vector<std::string> listNames() const {
        std::vector<std::string> names;
        for (const auto& [k, _] : tools_) names.push_back(k);
        return names;
    }

private:
    std::unordered_map<std::string, ToolDefinition> tools_;
};

class ModelGateway {
public:
    ModelGateway(const core::Config& cfg,
                 VectorStore& vectorStore,
                 ToolRegistry& tools,
                 security::AuditService& audit)
        : config_(cfg), vectorStore_(vectorStore), tools_(tools), audit_(audit) {}

    ChatResponse generate(const std::string& orgId,
                          const std::string& actorId,
                          const std::string& userMessage,
                          const std::string& modelOverride = "",
                          const std::string& systemPrompt = "You are the AetherCore AI Assistant.") {
        if (config_.promptInjectionGuard && security::PromptInjectionGuard::isSuspicious(userMessage)) {
            audit_.record("ai.prompt_injection_blocked", actorId, orgId, userMessage);
            throw core::ForbiddenException("Prompt blocked by AetherCore AI Security Policy (potential prompt injection).");
        }

        ChatResponse res;
        res.model = modelOverride.empty() ? config_.aiDefaultModel : modelOverride;

        // 1. RAG Retrieval (tenant-isolated)
        auto retrieved = vectorStore_.search(orgId, userMessage, 3);
        for (const auto& chunk : retrieved) {
            res.sources.push_back(chunk.source);
        }

        // 2. Intent & safe tool execution
        std::string lower = userMessage;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        std::string toolSummary;
        if ((lower.find("status") != std::string::npos || lower.find("health") != std::string::npos) &&
            tools_.hasTool("platform_status")) {
            auto toolOut = tools_.get("platform_status").execute(http::JsonValue::object(), orgId);
            res.toolsUsed.push_back("platform_status");
            audit_.record("ai.tool.executed", actorId, orgId, "platform_status");
            toolSummary = " [Tool: platform_status -> " + toolOut.dump() + "]";
        } else if ((lower.find("ticket") != std::string::npos || lower.find("support") != std::string::npos) &&
                   tools_.hasTool("create_support_ticket")) {
            auto toolOut = tools_.get("create_support_ticket").execute(
                http::JsonValue::object({{"summary", userMessage}}), orgId);
            res.toolsUsed.push_back("create_support_ticket");
            audit_.record("ai.tool.executed", actorId, orgId, "create_support_ticket");
            toolSummary = " [Tool: create_support_ticket -> " + toolOut.dump() + "]";
        }

        // 3. Construct response (uses RAG context + tool outputs; ready for live provider HTTP dispatch)
        std::ostringstream reply;
        if (!retrieved.empty()) {
            reply << "Based on your AetherCore knowledge base (" << retrieved.front().source << "): "
                  << retrieved.front().content;
        } else {
            reply << "AetherCore AI Runtime (" << res.model << ") processed your request: \""
                  << userMessage << "\".";
        }
        if (!toolSummary.empty()) {
            reply << "\n" << toolSummary;
        }

        res.reply = reply.str();
        res.promptTokens = static_cast<int>((systemPrompt.size() + userMessage.size()) / 4) + 12;
        res.completionTokens = static_cast<int>(res.reply.size() / 4) + 8;

        audit_.record("ai.chat.completed", actorId, orgId, "model=" + res.model);
        return res;
    }

private:
    const core::Config& config_;
    VectorStore& vectorStore_;
    ToolRegistry& tools_;
    security::AuditService& audit_;
};

} // namespace aether::ai
