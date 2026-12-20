#pragma once

#include <aether/core/config.hpp>
#include <aether/http/http.hpp>

#include <functional>
#include <sstream>
#include <string>
#include <vector>

namespace aether::routing {

using Middleware = std::function<http::Response(http::Request&, http::Handler)>;

struct Route {
    std::string method;
    std::string pattern;
    std::vector<std::string> segments;
    http::Handler handler;
};

class Router {
public:
    void use(Middleware mw) {
        middlewares_.push_back(std::move(mw));
    }

    void addRoute(const std::string& method, const std::string& pattern, http::Handler handler) {
        Route r;
        r.method = method;
        r.pattern = pattern;
        r.segments = splitPath(pattern);
        r.handler = std::move(handler);
        routes_.push_back(std::move(r));
    }

    void get(const std::string& pattern, http::Handler h) { addRoute("GET", pattern, std::move(h)); }
    void post(const std::string& pattern, http::Handler h) { addRoute("POST", pattern, std::move(h)); }
    void put(const std::string& pattern, http::Handler h) { addRoute("PUT", pattern, std::move(h)); }
    void del(const std::string& pattern, http::Handler h) { addRoute("DELETE", pattern, std::move(h)); }
    void options(const std::string& pattern, http::Handler h) { addRoute("OPTIONS", pattern, std::move(h)); }

    http::Response dispatch(http::Request& req) const {
        http::Handler finalHandler = [this](http::Request& r) -> http::Response {
            if (r.method == "OPTIONS") {
                http::Response res;
                res.statusCode = 204;
                res.statusText = "No Content";
                return res;
            }
            auto reqSegments = splitPath(r.path);
            for (const auto& route : routes_) {
                if (route.method != r.method) continue;
                if (match(route.segments, reqSegments, r.params)) {
                    return route.handler(r);
                }
            }
            return http::Response::error(404, "NOT_FOUND", "Route not found: " + r.method + " " + r.path, r.requestId);
        };

        http::Handler chain = finalHandler;
        for (auto it = middlewares_.rbegin(); it != middlewares_.rend(); ++it) {
            auto mw = *it;
            auto next = chain;
            chain = [mw, next](http::Request& r) { return mw(r, next); };
        }

        try {
            return chain(req);
        } catch (const core::AetherException& ex) {
            return http::Response::error(ex.statusCode(), ex.code(), ex.what(), req.requestId);
        } catch (const std::exception& ex) {
            return http::Response::error(500, "INTERNAL_ERROR", ex.what(), req.requestId);
        }
    }

private:
    std::vector<Middleware> middlewares_;
    std::vector<Route> routes_;

    static std::vector<std::string> splitPath(const std::string& path) {
        std::vector<std::string> out;
        std::istringstream iss(path);
        std::string seg;
        while (std::getline(iss, seg, '/')) {
            if (!seg.empty()) out.push_back(seg);
        }
        return out;
    }

    static bool match(const std::vector<std::string>& pattern,
                      const std::vector<std::string>& actual,
                      std::unordered_map<std::string, std::string>& params) {
        if (pattern.size() != actual.size()) return false;
        std::unordered_map<std::string, std::string> matched;
        for (size_t i = 0; i < pattern.size(); ++i) {
            if (!pattern[i].empty() && pattern[i][0] == ':') {
                matched[pattern[i].substr(1)] = actual[i];
            } else if (pattern[i] != actual[i]) {
                return false;
            }
        }
        for (auto& [k, v] : matched) params[k] = std::move(v);
        return true;
    }
};

} // namespace aether::routing
