#pragma once

#include <aether/core/config.hpp>
#include <aether/database/adapter.hpp>
#include <aether/logging/logger.hpp>

#include <mutex>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace aether::orm {

class QueryGuard {
public:
    QueryGuard(bool strictMode, bool preventNPlusOne, int slowThresholdMs, const logging::Logger& logger)
        : strictMode_(strictMode),
          preventNPlusOne_(preventNPlusOne),
          slowThresholdMs_(slowThresholdMs),
          logger_(logger) {}

    void recordRelationQuery(const std::string& requestId,
                             const std::string& table,
                             const std::string& relation) {
        if (!preventNPlusOne_) return;
        std::lock_guard<std::mutex> lock(mutex_);
        std::string key = requestId + ":" + table + "." + relation;
        int count = ++relationCounts_[key];
        if (count > 2) {
            std::string msg = "N+1 query detected on " + table + "." + relation +
                              " (" + std::to_string(count) + " calls). Use eager loading: Model::with({\"" +
                              relation + "\"})";
            logger_.warn(msg, {{"request_id", requestId}, {"table", table}, {"relation", relation}});
            if (strictMode_) {
                throw core::NPlusOneQueryException(msg);
            }
        }
    }

    void recordExecution(const std::string& requestId, const std::string& sql, double durationMs) {
        if (durationMs >= static_cast<double>(slowThresholdMs_)) {
            logger_.warn("Slow query detected",
                         {{"request_id", requestId},
                          {"sql", sql},
                          {"duration_ms", std::to_string(durationMs)}});
        }
    }

    void clearRequest(const std::string& requestId) {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto it = relationCounts_.begin(); it != relationCounts_.end();) {
            if (it->first.rfind(requestId + ":", 0) == 0) {
                it = relationCounts_.erase(it);
            } else {
                ++it;
            }
        }
    }

private:
    bool strictMode_;
    bool preventNPlusOne_;
    int slowThresholdMs_;
    const logging::Logger& logger_;
    std::mutex mutex_;
    std::unordered_map<std::string, int> relationCounts_;
};

class QueryBuilder {
public:
    explicit QueryBuilder(std::string table) : table_(std::move(table)) {}

    QueryBuilder& with(std::vector<std::string> relations) {
        for (auto& r : relations) eagerRelations_.push_back(std::move(r));
        return *this;
    }

    QueryBuilder& where(const std::string& column, const std::string& value, const std::string& op = "=") {
        wheres_.push_back({column, op, value});
        return *this;
    }

    QueryBuilder& forTenant(const std::string& organizationId) {
        return where("organization_id", organizationId);
    }

    QueryBuilder& withoutTrashed() {
        includeSoftDeleted_ = false;
        return *this;
    }

    QueryBuilder& withTrashed() {
        includeSoftDeleted_ = true;
        return *this;
    }

    QueryBuilder& orderBy(const std::string& column, const std::string& direction = "ASC") {
        orderBy_ = column + " " + direction;
        return *this;
    }

    QueryBuilder& paginate(int page, int perPage) {
        limit_ = perPage;
        offset_ = (page > 1 ? page - 1 : 0) * perPage;
        return *this;
    }

    std::pair<std::string, std::vector<std::string>> toSql() const {
        std::ostringstream oss;
        std::vector<std::string> params;
        oss << "SELECT * FROM " << table_;

        std::vector<std::string> clauses;
        if (!includeSoftDeleted_) {
            clauses.push_back("deleted_at IS NULL");
        }
        for (size_t i = 0; i < wheres_.size(); ++i) {
            clauses.push_back(wheres_[i].column + " " + wheres_[i].op + " $" + std::to_string(params.size() + 1));
            params.push_back(wheres_[i].value);
        }
        if (!clauses.empty()) {
            oss << " WHERE ";
            for (size_t i = 0; i < clauses.size(); ++i) {
                if (i > 0) oss << " AND ";
                oss << clauses[i];
            }
        }
        if (!orderBy_.empty()) oss << " ORDER BY " << orderBy_;
        if (limit_ > 0) oss << " LIMIT " << limit_ << " OFFSET " << offset_;
        return {oss.str(), params};
    }

    const std::vector<std::string>& eagerRelations() const { return eagerRelations_; }

    database::QueryResult get(database::DatabaseAdapter& adapter,
                              QueryGuard* guard = nullptr,
                              const std::string& requestId = "") const {
        auto [sql, params] = toSql();
        auto res = adapter.executePrepared(sql, params);
        if (guard) guard->recordExecution(requestId, sql, res.durationMs);
        return res;
    }

private:
    struct WhereClause {
        std::string column;
        std::string op;
        std::string value;
    };

    std::string table_;
    std::vector<std::string> eagerRelations_;
    std::vector<WhereClause> wheres_;
    std::string orderBy_;
    bool includeSoftDeleted_ = false;
    int limit_ = 0;
    int offset_ = 0;
};

} // namespace aether::orm
