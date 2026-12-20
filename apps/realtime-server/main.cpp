#include <aether/core/config.hpp>
#include <aether/http/http.hpp>
#include <aether/logging/logger.hpp>
#include <aether/routing/router.hpp>
#include <aether/security/security.hpp>
#include <aether/websocket/websocket.hpp>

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
    logging::Logger logger("aether-realtime");
    websocket::RealtimeHub hub;

    hub.publish("system", "status",
                http::JsonValue::object({{"service", "aether-realtime"}, {"state", "online"}}));

    routing::Router router;
    router.use(security::corsMiddleware(config.corsAllowedOrigins));
    router.use(security::requestLoggingMiddleware(logger));

    router.get("/health", [&config](http::Request&) {
        return http::Response::rawJson(http::JsonValue::object({
            {"status", "healthy"},
            {"service", "aether-realtime"},
            {"version", config.version}
        }), 200);
    });

    router.get("/events", [&hub](http::Request& req) {
        std::string channel = req.query.count("channel") ? req.query["channel"] : "system";
        auto events = hub.history(channel);
        http::Response res;
        res.statusCode = 200;
        res.statusText = "OK";
        res.headers["Content-Type"] = "text/event-stream";
        res.headers["Cache-Control"] = "no-cache";
        for (const auto& ev : events) {
            res.body += websocket::RealtimeHub::formatSseEvent(ev);
        }
        return res;
    });

    router.post("/publish", [&hub](http::Request& req) {
        auto body = req.json();
        std::string channel = body.at("channel").asString("system");
        std::string event = body.at("event").asString("message");
        hub.publish(channel, event, body.at("data"));
        return http::Response::ok(
            http::JsonValue::object({{"channel", channel}, {"event", event}}),
            "Realtime event published",
            req.requestId);
    });

    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);

    int bindPort = config.port != 8080 ? config.port : config.realtimePort;
    gServer = std::make_unique<http::HttpServer>(config.host, bindPort, logger);
    gServer->setHandler([&](http::Request& req) { return router.dispatch(req); });
    return gServer->start() ? 0 : 1;
}
