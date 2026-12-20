# AetherCore System Architecture

## Layered C++20 Runtime

Every HTTP request flows through a strict, testable layered pipeline:

```mermaid
flowchart TD
    M["Security & Observability Middleware (CORS, Logging, Rate Limit, JWT)"]
    C["Controller Layer (Input Extraction & Response Envelope)"]
    S["Service Layer (Business Rules, Policies & Audit Events)"]
    R["Repository Layer (Tenant-Isolated Data Access)"]
    O["ORM QueryBuilder & Automatic N+1 QueryGuard"]
    D["Database Adapters (PostgreSQL, MySQL, SQLite, MongoDB, Redis, ChromaDB)"]

    M --> C --> S --> R --> O --> D
```

## Automatic N+1 Query Prevention

Configured in `aether.config`:

```yaml
database:
  strict_mode: true
  prevent_n_plus_one: true
  slow_query_threshold_ms: 100
```

When a relationship query executes repeatedly within the same `request_id`, `aether::orm::QueryGuard` logs a structured warning recommending eager loading (`QueryBuilder::with({"orders", "profile"})`) and throws `NPlusOneQueryException` when `strict_mode` is enabled.

## Multi-Tenant Isolation

Every core table (`users`, `projects`, `files`, `audit_logs`) carries an indexed `organization_id` column. `QueryBuilder::forTenant(orgId)` and `auth::Policy::allow(...)` enforce tenant isolation at both the query and policy layers.

## AI Engine & Security Guardrails

1. **Prompt Injection Guard**: Inspects incoming prompts before model execution; blocks and records audit events on suspicious payloads.
2. **Tenant-Isolated RAG**: `VectorStore::search(orgId, query)` restricts retrieval strictly to chunks belonging to the caller's organization.
3. **Permissioned Tool Registry**: AI agents only invoke explicitly registered tools (`platform_status`, `create_support_ticket`) with full audit logging and zero direct SQL access.
