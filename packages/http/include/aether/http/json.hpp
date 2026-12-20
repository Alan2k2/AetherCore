#pragma once

#include <cctype>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

namespace aether::http {

class JsonValue {
public:
    using Object = std::map<std::string, JsonValue>;
    using Array = std::vector<JsonValue>;
    using Storage = std::variant<std::nullptr_t, bool, double, std::string, Array, Object>;

    JsonValue() : value_(nullptr) {}
    JsonValue(std::nullptr_t) : value_(nullptr) {}
    JsonValue(bool b) : value_(b) {}
    JsonValue(int i) : value_(static_cast<double>(i)) {}
    JsonValue(int64_t i) : value_(static_cast<double>(i)) {}
    JsonValue(double d) : value_(d) {}
    JsonValue(const char* s) : value_(std::string(s)) {}
    JsonValue(std::string s) : value_(std::move(s)) {}
    JsonValue(Array arr) : value_(std::move(arr)) {}
    JsonValue(Object obj) : value_(std::move(obj)) {}

    static JsonValue object(Object obj = {}) { return JsonValue(std::move(obj)); }
    static JsonValue array(Array arr = {}) { return JsonValue(std::move(arr)); }

    bool isNull() const { return std::holds_alternative<std::nullptr_t>(value_); }
    bool isBool() const { return std::holds_alternative<bool>(value_); }
    bool isNumber() const { return std::holds_alternative<double>(value_); }
    bool isString() const { return std::holds_alternative<std::string>(value_); }
    bool isArray() const { return std::holds_alternative<Array>(value_); }
    bool isObject() const { return std::holds_alternative<Object>(value_); }

    bool asBool(bool fallback = false) const {
        return isBool() ? std::get<bool>(value_) : fallback;
    }

    double asNumber(double fallback = 0.0) const {
        return isNumber() ? std::get<double>(value_) : fallback;
    }

    int asInt(int fallback = 0) const {
        return isNumber() ? static_cast<int>(std::get<double>(value_)) : fallback;
    }

    std::string asString(const std::string& fallback = "") const {
        return isString() ? std::get<std::string>(value_) : fallback;
    }

    const Array& asArray() const {
        static const Array empty;
        return isArray() ? std::get<Array>(value_) : empty;
    }

    const Object& asObject() const {
        static const Object empty;
        return isObject() ? std::get<Object>(value_) : empty;
    }

    JsonValue& operator[](const std::string& key) {
        if (!isObject()) value_ = Object{};
        return std::get<Object>(value_)[key];
    }

    bool contains(const std::string& key) const {
        if (!isObject()) return false;
        const auto& obj = std::get<Object>(value_);
        return obj.find(key) != obj.end();
    }

    const JsonValue& at(const std::string& key) const {
        static const JsonValue nullVal;
        if (!isObject()) return nullVal;
        const auto& obj = std::get<Object>(value_);
        auto it = obj.find(key);
        return it != obj.end() ? it->second : nullVal;
    }

    void push_back(JsonValue v) {
        if (!isArray()) value_ = Array{};
        std::get<Array>(value_).push_back(std::move(v));
    }

    std::string dump() const {
        std::ostringstream oss;
        serialize(oss);
        return oss.str();
    }

    static JsonValue parse(const std::string& input) {
        size_t pos = 0;
        skipWs(input, pos);
        if (pos >= input.size()) return JsonValue::object();
        return parseValue(input, pos);
    }

private:
    Storage value_;

    static std::string escape(const std::string& s) {
        std::string out;
        out.reserve(s.size() + 8);
        for (char c : s) {
            switch (c) {
                case '"':  out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\b': out += "\\b"; break;
                case '\f': out += "\\f"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                default:   out += c; break;
            }
        }
        return out;
    }

    void serialize(std::ostringstream& oss) const {
        if (isNull()) {
            oss << "null";
        } else if (isBool()) {
            oss << (std::get<bool>(value_) ? "true" : "false");
        } else if (isNumber()) {
            double d = std::get<double>(value_);
            if (d == static_cast<int64_t>(d)) {
                oss << static_cast<int64_t>(d);
            } else {
                oss << d;
            }
        } else if (isString()) {
            oss << "\"" << escape(std::get<std::string>(value_)) << "\"";
        } else if (isArray()) {
            oss << "[";
            const auto& arr = std::get<Array>(value_);
            for (size_t i = 0; i < arr.size(); ++i) {
                if (i > 0) oss << ",";
                arr[i].serialize(oss);
            }
            oss << "]";
        } else if (isObject()) {
            oss << "{";
            const auto& obj = std::get<Object>(value_);
            bool first = true;
            for (const auto& [k, v] : obj) {
                if (!first) oss << ",";
                first = false;
                oss << "\"" << escape(k) << "\":";
                v.serialize(oss);
            }
            oss << "}";
        }
    }

    static void skipWs(const std::string& s, size_t& pos) {
        while (pos < s.size() && std::isspace(static_cast<unsigned char>(s[pos]))) ++pos;
    }

    static JsonValue parseValue(const std::string& s, size_t& pos) {
        skipWs(s, pos);
        if (pos >= s.size()) return nullptr;
        char c = s[pos];
        if (c == '{') return parseObject(s, pos);
        if (c == '[') return parseArray(s, pos);
        if (c == '"') return JsonValue(parseString(s, pos));
        if (c == 't' && s.compare(pos, 4, "true") == 0) { pos += 4; return JsonValue(true); }
        if (c == 'f' && s.compare(pos, 5, "false") == 0) { pos += 5; return JsonValue(false); }
        if (c == 'n' && s.compare(pos, 4, "null") == 0) { pos += 4; return JsonValue(nullptr); }
        return parseNumber(s, pos);
    }

    static std::string parseString(const std::string& s, size_t& pos) {
        ++pos; // skip opening quote
        std::string out;
        while (pos < s.size() && s[pos] != '"') {
            if (s[pos] == '\\' && pos + 1 < s.size()) {
                ++pos;
                switch (s[pos]) {
                    case '"': out += '"'; break;
                    case '\\': out += '\\'; break;
                    case 'n': out += '\n'; break;
                    case 'r': out += '\r'; break;
                    case 't': out += '\t'; break;
                    default: out += s[pos]; break;
                }
            } else {
                out += s[pos];
            }
            ++pos;
        }
        if (pos < s.size() && s[pos] == '"') ++pos;
        return out;
    }

    static JsonValue parseNumber(const std::string& s, size_t& pos) {
        size_t start = pos;
        if (pos < s.size() && (s[pos] == '-' || s[pos] == '+')) ++pos;
        while (pos < s.size() && (std::isdigit(static_cast<unsigned char>(s[pos])) || s[pos] == '.' || s[pos] == 'e' || s[pos] == 'E' || s[pos] == '-' || s[pos] == '+')) {
            ++pos;
        }
        try {
            return JsonValue(std::stod(s.substr(start, pos - start)));
        } catch (...) {
            return JsonValue(0.0);
        }
    }

    static JsonValue parseArray(const std::string& s, size_t& pos) {
        ++pos; // skip '['
        Array arr;
        skipWs(s, pos);
        if (pos < s.size() && s[pos] == ']') { ++pos; return JsonValue(std::move(arr)); }
        while (pos < s.size()) {
            arr.push_back(parseValue(s, pos));
            skipWs(s, pos);
            if (pos < s.size() && s[pos] == ',') { ++pos; continue; }
            if (pos < s.size() && s[pos] == ']') { ++pos; break; }
            break;
        }
        return JsonValue(std::move(arr));
    }

    static JsonValue parseObject(const std::string& s, size_t& pos) {
        ++pos; // skip '{'
        Object obj;
        skipWs(s, pos);
        if (pos < s.size() && s[pos] == '}') { ++pos; return JsonValue(std::move(obj)); }
        while (pos < s.size()) {
            skipWs(s, pos);
            if (pos >= s.size() || s[pos] != '"') break;
            std::string key = parseString(s, pos);
            skipWs(s, pos);
            if (pos < s.size() && s[pos] == ':') ++pos;
            obj[key] = parseValue(s, pos);
            skipWs(s, pos);
            if (pos < s.size() && s[pos] == ',') { ++pos; continue; }
            if (pos < s.size() && s[pos] == '}') { ++pos; break; }
            break;
        }
        return JsonValue(std::move(obj));
    }
};

} // namespace aether::http
