# Changelog

All notable changes to **AetherCore** are documented in this file.

## [2.0.0] — 2026-12-20

### Added
- **Feature Flags Engine (`packages/flags`)**: Dynamic kill switches, deterministic hash-based percentage rollouts, organization allowlists, and `/api/v2/flags` + `/api/v2/flags/evaluate` endpoints.
- **Durable Workflow Engine (`packages/workflows`)**: Multi-step pipeline orchestration with automatic step retries, execution timing traces, and built-in workflows (`wf_rag_ingest`, `wf_tenant_provision`, `wf_security_audit`) at `/api/v2/workflows` and `/api/v2/workflows/run`.
- **Prometheus & JSON Telemetry (`packages/metrics`, `modules/analytics`)**: Live `/metrics` Prometheus exposition format, `/api/v2/metrics`, and `/api/v2/analytics` tracking latency histograms (avg/p95), request/error counts, AI tokens, blocked prompt injections, and workflow runs.
- **Signed Outbound Webhooks (`packages/webhooks`)**: Tenant-scoped webhook registrations with `sha256=` payload signatures and delivery tracking (`/api/v2/webhooks`, `/api/v2/webhooks/test`).
- **Scoped API Keys (`modules/api_keys`)**: Full API key lifecycle (`GET/POST /api/v2/api-keys`, `DELETE /api/v2/api-keys/:id`) with one-time secret reveal and `X-API-Key` middleware authentication.
- **GraphQL Gateway (`modules/graphql`)**: Native C++20 GraphQL endpoint at `POST /graphql` querying `health`, `projects`, `flags`, `workflows`, and `metrics`.
- **New AI Agent Tools**: Added `evaluate_feature_flag` and `trigger_workflow` to the AI Tool Registry.
- **Dashboard v2.0.0**: Added interactive **Workflows**, **Feature Flags**, **GraphQL Playground**, and **API Keys & Webhooks** tabs in the Next.js 15 console.
- **Expanded Tests**: Added 5 new C++20 unit tests and 4 new integration smoke tests covering all v2.0.0 subsystems.

## [0.1.0] — 2026-12-20

### Added
- Initial AetherCore C++20 runtime, layered domain modules, ORM with automatic N+1 query prevention, multi-tenant JWT auth, AI Gateway & RAG, Next.js 15 dashboard, Render Blueprint, and GitHub Actions CI.
