#pragma once

#include <aether/core/config.hpp>
#include <aether/http/json.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace aether::auth {

struct AuthUser {
    std::string id;
    std::string email;
    std::string name;
    std::string role;           // owner | admin | developer | analyst | viewer
    std::string organizationId;
    std::set<std::string> permissions;

    bool hasPermission(const std::string& perm) const {
        if (role == "owner" || role == "admin") return true;
        return permissions.count(perm) > 0;
    }
};

class Policy {
public:
    explicit Policy(std::string action) : action_(std::move(action)) {}

    static Policy allow(const std::string& action) {
        return Policy(action);
    }

    Policy& when(bool condition) {
        allowed_ = allowed_ && condition;
        return *this;
    }

    bool check() const { return allowed_; }

    void enforce() const {
        if (!allowed_) {
            throw core::ForbiddenException("Policy denied action: " + action_);
        }
    }

private:
    std::string action_;
    bool allowed_ = true;
};

class CryptoUtil {
public:
    static std::string fnv1aHex(const std::string& data) {
        uint64_t h1 = 14695981039346656037ULL;
        uint64_t h2 = 1099511628211ULL;
        for (unsigned char c : data) {
            h1 ^= c;
            h1 *= 1099511628211ULL;
            h2 ^= static_cast<uint64_t>(c) << 8;
            h2 *= 14695981039346656037ULL;
        }
        std::ostringstream oss;
        oss << std::hex << std::setfill('0') << std::setw(16) << h1 << std::setw(16) << h2;
        return oss.str();
    }

    static std::string hashPassword(const std::string& password, const std::string& salt = "aether_v1_salt") {
        std::string acc = salt + ":" + password;
        for (int i = 0; i < 1000; ++i) {
            acc = fnv1aHex(acc + ":" + salt);
        }
        return "aether_pbkdf$" + salt + "$" + acc;
    }

    static bool verifyPassword(const std::string& password, const std::string& storedHash) {
        return hashPassword(password) == storedHash;
    }

    static std::string base64UrlEncode(const std::string& in) {
        static const char* table = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
        std::string out;
        int val = 0, valb = -6;
        for (unsigned char c : in) {
            val = (val << 8) + c;
            valb += 8;
            while (valb >= 0) {
                out.push_back(table[(val >> valb) & 0x3F]);
                valb -= 6;
            }
        }
        if (valb > -6) out.push_back(table[((val << 8) >> (valb + 8)) & 0x3F]);
        return out;
    }

    static std::string base64UrlDecode(const std::string& in) {
        std::vector<int> T(256, -1);
        static const char* table = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
        for (int i = 0; i < 64; i++) T[static_cast<unsigned char>(table[i])] = i;
        std::string out;
        int val = 0, valb = -8;
        for (unsigned char c : in) {
            if (T[c] == -1) break;
            val = (val << 6) + T[c];
            valb += 6;
            if (valb >= 0) {
                out.push_back(static_cast<char>((val >> valb) & 0xFF));
                valb -= 8;
            }
        }
        return out;
    }
};

class TokenService {
public:
    explicit TokenService(std::string secret) : secret_(std::move(secret)) {}

    std::string sign(const AuthUser& user, int ttlSeconds = 86400) const {
        auto now = std::chrono::duration_cast<std::chrono::seconds>(
                       std::chrono::system_clock::now().time_since_epoch())
                       .count();
        http::JsonValue header = http::JsonValue::object({{"alg", "HS256"}, {"typ", "JWT"}});
        http::JsonValue payload = http::JsonValue::object({
            {"sub", user.id},
            {"email", user.email},
            {"name", user.name},
            {"role", user.role},
            {"org_id", user.organizationId},
            {"iat", static_cast<int64_t>(now)},
            {"exp", static_cast<int64_t>(now + ttlSeconds)}
        });

        std::string hEnc = CryptoUtil::base64UrlEncode(header.dump());
        std::string pEnc = CryptoUtil::base64UrlEncode(payload.dump());
        std::string sig = CryptoUtil::fnv1aHex(hEnc + "." + pEnc + "." + secret_);
        return hEnc + "." + pEnc + "." + sig;
    }

    bool verify(const std::string& token, AuthUser& outUser) const {
        auto p1 = token.find('.');
        if (p1 == std::string::npos) return false;
        auto p2 = token.find('.', p1 + 1);
        if (p2 == std::string::npos) return false;

        std::string hEnc = token.substr(0, p1);
        std::string pEnc = token.substr(p1 + 1, p2 - p1 - 1);
        std::string sig = token.substr(p2 + 1);

        std::string expectedSig = CryptoUtil::fnv1aHex(hEnc + "." + pEnc + "." + secret_);
        if (sig != expectedSig) return false;

        std::string payloadJson = CryptoUtil::base64UrlDecode(pEnc);
        http::JsonValue payload = http::JsonValue::parse(payloadJson);

        auto now = std::chrono::duration_cast<std::chrono::seconds>(
                       std::chrono::system_clock::now().time_since_epoch())
                       .count();
        if (payload.at("exp").asNumber() < static_cast<double>(now)) return false;

        outUser.id = payload.at("sub").asString();
        outUser.email = payload.at("email").asString();
        outUser.name = payload.at("name").asString();
        outUser.role = payload.at("role").asString();
        outUser.organizationId = payload.at("org_id").asString();
        return !outUser.id.empty();
    }

private:
    std::string secret_;
};

} // namespace aether::auth
