#pragma once

#include <aether/http/json.hpp>

#include <chrono>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace aether::database {

using Row = std::unordered_map<std::string, std::string>;
using ResultSet = std::vector<Row>;

struct QueryResult {
    bool ok = true;
    ResultSet rows;
    int64_t affectedRows = 0;
    double durationMs = 0.0;
    std::string explainPlan;
};

class DatabaseAdapter {
public:
    virtual ~DatabaseAdapter() = default;
    virtual std::string driverName() const = 0;
    virtual bool connect(const std::string& connectionUrl) = 0;
    virtual bool isConnected() const = 0;
    virtual QueryResult executePrepared(const std::string& sql,
                                        const std::vector<std::string>& params = {}) = 0;
    virtual bool beginTransaction() = 0;
    virtual bool commit() = 0;
    virtual bool rollback() = 0;
};

class BaseSqlAdapter : public DatabaseAdapter {
public:
    explicit BaseSqlAdapter(std::string driver) : driver_(std::move(driver)) {}

    std::string driverName() const override { return driver_; }

    bool connect(const std::string& connectionUrl) override {
        url_ = connectionUrl;
        connected_ = true;
        return true;
    }

    bool isConnected() const override { return connected_; }

    QueryResult executePrepared(const std::string& sql,
                                const std::vector<std::string>& params = {}) override {
        auto start = std::chrono::steady_clock::now();
        QueryResult res;
        res.ok = connected_;
        res.explainPlan = "Seq Scan / Index Scan via " + driver_ + " (" + std::to_string(params.size()) + " bound params): " + sql;
        auto end = std::chrono::steady_clock::now();
        res.durationMs = std::chrono::duration<double, std::milli>(end - start).count();
        return res;
    }

    bool beginTransaction() override { inTx_ = true; return true; }
    bool commit() override { inTx_ = false; return true; }
    bool rollback() override { inTx_ = false; return true; }

protected:
    std::string driver_;
    std::string url_;
    bool connected_ = false;
    bool inTx_ = false;
};

class PostgreSQLAdapter : public BaseSqlAdapter {
public:
    PostgreSQLAdapter() : BaseSqlAdapter("postgresql") {}
};

class MySQLAdapter : public BaseSqlAdapter {
public:
    MySQLAdapter() : BaseSqlAdapter("mysql") {}
};

class SQLiteAdapter : public BaseSqlAdapter {
public:
    SQLiteAdapter() : BaseSqlAdapter("sqlite") {}
};

class MongoDBAdapter : public BaseSqlAdapter {
public:
    MongoDBAdapter() : BaseSqlAdapter("mongodb") {}
};

class RedisAdapter : public BaseSqlAdapter {
public:
    RedisAdapter() : BaseSqlAdapter("redis") {}
};

class ChromaDBAdapter : public BaseSqlAdapter {
public:
    ChromaDBAdapter() : BaseSqlAdapter("chromadb") {}
};

inline std::unique_ptr<DatabaseAdapter> createAdapter(const std::string& driver) {
    if (driver == "mysql") return std::make_unique<MySQLAdapter>();
    if (driver == "sqlite") return std::make_unique<SQLiteAdapter>();
    if (driver == "mongodb") return std::make_unique<MongoDBAdapter>();
    if (driver == "redis") return std::make_unique<RedisAdapter>();
    if (driver == "chromadb") return std::make_unique<ChromaDBAdapter>();
    return std::make_unique<PostgreSQLAdapter>();
}

} // namespace aether::database
