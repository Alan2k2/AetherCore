#pragma once

#include <aether/http/json.hpp>
#include <aether/logging/logger.hpp>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <functional>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using SocketType = SOCKET;
#define CLOSE_SOCKET closesocket
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using SocketType = int;
#define INVALID_SOCKET (-1)
#define CLOSE_SOCKET close
#endif

namespace aether::http {

struct Request {
    std::string method;
    std::string path;
    std::string rawQuery;
    std::string body;
    std::string remoteIp = "127.0.0.1";
    std::string requestId;

    std::unordered_map<std::string, std::string> headers;
    std::unordered_map<std::string, std::string> params;
    std::unordered_map<std::string, std::string> query;

    // Populated by auth middleware
    std::string userId;
    std::string userEmail;
    std::string userRole;
    std::string organizationId;
    bool authenticated = false;

    std::string header(const std::string& key) const {
        std::string lower = key;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        auto it = headers.find(lower);
        return it != headers.end() ? it->second : "";
    }

    JsonValue json() const {
        return JsonValue::parse(body);
    }
};

struct Response {
    int statusCode = 200;
    std::string statusText = "OK";
    std::string body;
    std::unordered_map<std::string, std::string> headers{
        {"Content-Type", "application/json; charset=utf-8"},
        {"X-Powered-By", "AetherCore/0.1.0"},
        {"X-Content-Type-Options", "nosniff"},
        {"X-Frame-Options", "DENY"},
        {"Referrer-Policy", "strict-origin-when-cross-origin"}
    };

    static std::string reasonPhrase(int code) {
        switch (code) {
            case 200: return "OK";
            case 201: return "Created";
            case 202: return "Accepted";
            case 204: return "No Content";
            case 400: return "Bad Request";
            case 401: return "Unauthorized";
            case 403: return "Forbidden";
            case 404: return "Not Found";
            case 409: return "Conflict";
            case 429: return "Too Many Requests";
            default:  return "Internal Server Error";
        }
    }

    static Response rawJson(const JsonValue& payload, int code = 200) {
        Response res;
        res.statusCode = code;
        res.statusText = reasonPhrase(code);
        res.body = payload.dump();
        return res;
    }

    static Response ok(const JsonValue& data,
                       const std::string& message = "Operation completed successfully",
                       const std::string& requestId = "") {
        JsonValue meta = JsonValue::object({{"version", "v1"}});
        if (!requestId.empty()) meta["request_id"] = requestId;
        JsonValue envelope = JsonValue::object({
            {"success", true},
            {"data", data},
            {"message", message},
            {"meta", meta}
        });
        return rawJson(envelope, 200);
    }

    static Response created(const JsonValue& data,
                            const std::string& message = "Resource created",
                            const std::string& requestId = "") {
        JsonValue meta = JsonValue::object({{"version", "v1"}});
        if (!requestId.empty()) meta["request_id"] = requestId;
        JsonValue envelope = JsonValue::object({
            {"success", true},
            {"data", data},
            {"message", message},
            {"meta", meta}
        });
        return rawJson(envelope, 201);
    }

    static Response accepted(const JsonValue& data,
                             const std::string& message = "Job queued",
                             const std::string& requestId = "") {
        JsonValue meta = JsonValue::object({{"version", "v1"}});
        if (!requestId.empty()) meta["request_id"] = requestId;
        JsonValue envelope = JsonValue::object({
            {"success", true},
            {"data", data},
            {"message", message},
            {"meta", meta}
        });
        return rawJson(envelope, 202);
    }

    static Response error(int code,
                          const std::string& errorCode,
                          const std::string& message,
                          const std::string& requestId = "",
                          const JsonValue& fields = JsonValue::object()) {
        JsonValue err = JsonValue::object({
            {"code", errorCode},
            {"message", message}
        });
        if (fields.isObject() && !fields.asObject().empty()) {
            err["fields"] = fields;
        }
        JsonValue meta = JsonValue::object({{"version", "v1"}});
        if (!requestId.empty()) meta["request_id"] = requestId;
        JsonValue envelope = JsonValue::object({
            {"success", false},
            {"error", err},
            {"meta", meta}
        });
        return rawJson(envelope, code);
    }

    std::string serialize() const {
        std::ostringstream oss;
        oss << "HTTP/1.1 " << statusCode << " " << statusText << "\r\n";
        for (const auto& [k, v] : headers) {
            oss << k << ": " << v << "\r\n";
        }
        oss << "Content-Length: " << body.size() << "\r\n";
        oss << "Connection: close\r\n\r\n";
        oss << body;
        return oss.str();
    }
};

using Handler = std::function<Response(Request&)>;

class HttpServer {
public:
    HttpServer(std::string host, int port, const logging::Logger& logger)
        : host_(std::move(host)), port_(port), logger_(logger) {}

    void setHandler(Handler handler) { handler_ = std::move(handler); }

    bool start() {
#ifdef _WIN32
        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) return false;
#endif
        serverFd_ = socket(AF_INET, SOCK_STREAM, 0);
        if (serverFd_ == INVALID_SOCKET) {
            logger_.error("Failed to create listening socket");
            return false;
        }

        int opt = 1;
        setsockopt(serverFd_, SOL_SOCKET, SO_REUSEADDR,
                   reinterpret_cast<const char*>(&opt), sizeof(opt));

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(static_cast<uint16_t>(port_));
        if (host_ == "0.0.0.0" || host_.empty()) {
            addr.sin_addr.s_addr = INADDR_ANY;
        } else {
            inet_pton(AF_INET, host_.c_str(), &addr.sin_addr);
        }

        if (bind(serverFd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
            logger_.error("Failed to bind socket", {{"host", host_}, {"port", std::to_string(port_)}});
            CLOSE_SOCKET(serverFd_);
            return false;
        }

        if (listen(serverFd_, 128) < 0) {
            logger_.error("Failed to listen on socket");
            CLOSE_SOCKET(serverFd_);
            return false;
        }

        running_ = true;
        logger_.info("AetherCore HTTP server listening",
                     {{"host", host_}, {"port", std::to_string(port_)}});

        while (running_) {
            sockaddr_in clientAddr{};
            socklen_t clientLen = sizeof(clientAddr);
            SocketType clientFd = accept(serverFd_, reinterpret_cast<sockaddr*>(&clientAddr), &clientLen);
            if (clientFd == INVALID_SOCKET) continue;

            char ipBuf[INET_ADDRSTRLEN]{};
            inet_ntop(AF_INET, &clientAddr.sin_addr, ipBuf, sizeof(ipBuf));
            std::string clientIp(ipBuf);

            std::thread(&HttpServer::handleClient, this, clientFd, clientIp).detach();
        }
        return true;
    }

    void stop() {
        running_ = false;
        if (serverFd_ != INVALID_SOCKET) {
            CLOSE_SOCKET(serverFd_);
            serverFd_ = INVALID_SOCKET;
        }
    }

private:
    std::string host_;
    int port_;
    const logging::Logger& logger_;
    Handler handler_;
    SocketType serverFd_ = INVALID_SOCKET;
    std::atomic<bool> running_{false};

    static Request parseRequest(const std::string& raw, const std::string& remoteIp) {
        Request req;
        req.remoteIp = remoteIp;
        req.requestId = logging::generateRequestId();

        auto headerEnd = raw.find("\r\n\r\n");
        std::string head = (headerEnd == std::string::npos) ? raw : raw.substr(0, headerEnd);
        if (headerEnd != std::string::npos) {
            req.body = raw.substr(headerEnd + 4);
        }

        std::istringstream iss(head);
        std::string requestLine;
        std::getline(iss, requestLine);
        if (!requestLine.empty() && requestLine.back() == '\r') requestLine.pop_back();

        std::istringstream rl(requestLine);
        std::string target;
        rl >> req.method >> target;

        auto qPos = target.find('?');
        if (qPos != std::string::npos) {
            req.path = target.substr(0, qPos);
            req.rawQuery = target.substr(qPos + 1);
            std::istringstream qss(req.rawQuery);
            std::string pair;
            while (std::getline(qss, pair, '&')) {
                auto eq = pair.find('=');
                if (eq != std::string::npos) {
                    req.query[pair.substr(0, eq)] = pair.substr(eq + 1);
                }
            }
        } else {
            req.path = target;
        }

        std::string line;
        while (std::getline(iss, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            auto colon = line.find(':');
            if (colon == std::string::npos) continue;
            std::string key = line.substr(0, colon);
            std::string val = line.substr(colon + 1);
            std::transform(key.begin(), key.end(), key.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            auto first = val.find_first_not_of(" \t");
            if (first != std::string::npos) val = val.substr(first);
            req.headers[key] = val;
        }
        return req;
    }

    void handleClient(SocketType clientFd, const std::string& remoteIp) {
        std::string raw;
        char buffer[8192];
        int bytesRead = recv(clientFd, buffer, sizeof(buffer), 0);
        if (bytesRead > 0) {
            raw.append(buffer, bytesRead);
            // Read remaining body if Content-Length exceeds initial buffer
            auto headerEnd = raw.find("\r\n\r\n");
            if (headerEnd != std::string::npos) {
                Request preview = parseRequest(raw, remoteIp);
                std::string clStr = preview.header("content-length");
                if (!clStr.empty()) {
                    size_t expectedBody = std::stoul(clStr);
                    size_t totalExpected = headerEnd + 4 + expectedBody;
                    while (raw.size() < totalExpected && raw.size() < 10 * 1024 * 1024) {
                        int more = recv(clientFd, buffer, sizeof(buffer), 0);
                        if (more <= 0) break;
                        raw.append(buffer, more);
                    }
                }
            }

            Request req = parseRequest(raw, remoteIp);
            Response res = handler_ ? handler_(req)
                                    : Response::error(404, "NOT_FOUND", "No handler registered", req.requestId);
            res.headers["X-Request-Id"] = req.requestId;
            std::string wire = res.serialize();
            send(clientFd, wire.c_str(), static_cast<int>(wire.size()), 0);
        }
        CLOSE_SOCKET(clientFd);
    }
};

} // namespace aether::http
