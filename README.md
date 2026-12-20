<div align="center">

# AetherCore

### AI-Native Application Platform Powered by a High-Performance C++20 Runtime

[![CI](https://github.com/Alan2k2/AetherCore/actions/workflows/ci.yml/badge.svg)](https://github.com/Alan2k2/AetherCore/actions/workflows/ci.yml)
[![Version](https://img.shields.io/badge/Version-2.0.0-6366F1?style=flat)](CHANGELOG.md)
[![C++20](https://img.shields.io/badge/Runtime-C%2B%2B20-00599C?style=flat&logo=cplusplus&logoColor=white)](CMakeLists.txt)
[![Next.js 15](https://img.shields.io/badge/Dashboard-Next.js%2015-000000?style=flat&logo=nextdotjs&logoColor=white)](frontend/dashboard)
[![Docker](https://img.shields.io/badge/Container-Docker-2496ED?style=flat&logo=docker&logoColor=white)](Dockerfile)
[![Render](https://img.shields.io/badge/Backend-Render-46E3B7?style=flat&logo=render&logoColor=black)](https://aether-api-p5kz.onrender.com/health)
[![Vercel](https://img.shields.io/badge/Frontend-Vercel-000000?style=flat&logo=vercel&logoColor=white)](https://dashboard-two-ashy-76ox9cbj3a.vercel.app)
[![License: MIT](https://img.shields.io/badge/License-MIT-10B981?style=flat)](LICENSE)

<br />

**[Live Dashboard](https://dashboard-two-ashy-76ox9cbj3a.vercel.app)** · **[Live C++20 API](https://aether-api-p5kz.onrender.com)** · **[Health Probe](https://aether-api-p5kz.onrender.com/health)** · **[API Reference](docs/API.md)** · **[Architecture](docs/ARCHITECTURE.md)**

<br />

[![Deploy to Render](https://render.com/images/deploy-to-render-button.svg)](https://render.com/deploy?repo=https://github.com/Alan2k2/AetherCore)
&nbsp;&nbsp;
[![Deploy with Vercel](https://vercel.com/button)](https://vercel.com/new/clone?repository-url=https://github.com/Alan2k2/AetherCore&root-directory=frontend/dashboard)

</div>

---

## Table of Contents

- [Why AetherCore?](#why-aethercore)
- [Live Production Environment](#live-production-environment)
- [System Architecture](#system-architecture)
- [Core Capabilities](#core-capabilities)
- [Code Highlights](#code-highlights)
- [Repository Structure](#repository-structure)
- [Quick Start](#quick-start)
- [REST API Overview](#rest-api-overview)
- [Configuration & Environment Variables](#configuration--environment-variables)
- [Cloud Deployment (Render + Vercel)](#cloud-deployment-render--vercel)
- [Security Architecture](#security-architecture)
- [Roadmap](#roadmap)
- [Contributing & License](#contributing--license)

---

## Why AetherCore?

Modern AI applications typically require gluing together separate frameworks for REST APIs, authentication, multi-tenant data isolation, background queues, real-time streaming, RAG pipelines, and security guardrails.

**AetherCore** consolidates the entire stack into a **zero-bloat, production-oriented C++20 runtime** paired with a **Next.js 15 developer console**:

- **Sub-millisecond C++20 core** — zero external C++ runtime dependencies, multi-threaded POSIX/WinSock HTTP/1.1 engine, native JSON codec, and deterministic memory behavior.
- **AI-Native by design** — unified Model Gateway, tenant-isolated Vector RAG, permission-checked Tool Registry, and built-in prompt-injection defense.
- **Enterprise Multi-Tenancy** — strict `organization_id` scoping, JWT authentication, RBAC/PBAC policy enforcement, and immutable audit logging.
- **Automatic N+1 Query Prevention** — built-in ORM `QueryGuard` detects repeated relationship lookups per request, warns in development, and halts N+1 regressions in `strict_mode`.
- **Cloud-Native Split Deployment** — stateless frontend & WebAssembly assets on **Vercel**, long-running C++20 microservices on **Render**, and managed SQL/Redis/Vector storage.

---

## Live Production Environment

| Service | Host | Live URL | Status |
|---|---|---|---|
| **Developer Dashboard** | Vercel Edge | https://dashboard-two-ashy-76ox9cbj3a.vercel.app | Live (Connected to Render API) |
| **C++20 API Server** | Render (Docker) | https://aether-api-p5kz.onrender.com | Live (`GET /health`) |
| **CI/CD Pipeline** | GitHub Actions | [Workflow Runs](https://github.com/Alan2k2/AetherCore/actions) | Automated C++20 + CTest + Docker + Next.js |

---

## System Architecture

### High-Level Platform Topology

```mermaid
flowchart TD
    U["Client / Browser"]
    V["Vercel Edge — Next.js 15 Dashboard & Docs"]
    G["API Gateway & Security Middleware<br/>CORS · Rate Limit · JWT · Request ID"]
    A["Render — C++20 API Runtime (aether-api)"]
    AI["AI Engine<br/>Model Gateway · RAG · Tool Policy · Prompt Guard"]
    ORM["ORM & N+1 QueryGuard<br/>PostgreSQL · MySQL · Redis · ChromaDB"]
    Q["Background Workers<br/>aether-worker · aether-scheduler"]
    RT["Realtime Server<br/>aether-realtime (SSE / WebSockets)"]
    OBS["Observability<br/>Structured JSON Logs · Audit Trail"]

    U --> V
    V -->|HTTPS JSON| G
    G --> A
    A --> AI
    A --> ORM
    A --> Q
    A --> RT
    A --> OBS
```

### Strict Layered C++20 Request Pipeline

```mermaid
flowchart LR
    MW["Middleware<br/>CORS · Auth · RateLimit"] --> CTRL["Controller<br/>Validation · DTOs"]
    CTRL --> SVC["Service<br/>Business Rules · Audit"]
    SVC --> REPO["Repository<br/>Tenant Isolation"]
    REPO --> ORM["ORM & QueryGuard<br/>Eager Loading · N+1 Check"]
    ORM --> DB["Database Adapter<br/>Prepared Statements"]
```

---

## Core Capabilities

| Domain | Included Features |
|---|---|
| **HTTP & Routing** | Multi-threaded C++20 HTTP/1.1 server (`0.0.0.0:$PORT`), path-parameter router (`/api/v1/:id`), standardized JSON response & error envelopes |
| **ORM & Database** | `PostgreSQLAdapter`, `MySQLAdapter`, `SQLiteAdapter`, `MongoDBAdapter`, `RedisAdapter`, `ChromaDBAdapter`, prepared statements, pagination, soft deletes, **automatic N+1 detection** |
| **Auth & Security** | Password hashing, HS256 JWT issuance & verification, RBAC/PBAC `Policy::allow(...)`, tenant isolation (`organization_id`), token-bucket rate limiting, CORS, security headers, audit logs |
| **AI Engine** | Unified Model Gateway (OpenAI / Anthropic / Google / Ollama-compatible), tenant-scoped RAG chunking & search, permissioned Tool Registry, prompt-injection detection |
| **Async & Realtime** | Background `JobQueue` with `job_id` status tracking, dedicated `aether-worker`, cron `aether-scheduler`, and SSE/WebSocket `aether-realtime` service |
| **Developer Console** | Next.js 15 + TypeScript + Tailwind CSS dashboard for Projects, AI Chat & RAG testing, Auth/RBAC inspection, Audit Logs, and API docs |

---

## Code Highlights

### 1. Automatic N+1 Query Prevention & Tenant-Scoped ORM
```cpp
// Safe eager-loaded, tenant-isolated, paginated query
aether::orm::QueryBuilder qb("projects");
auto result = qb.with({"orders", "profile"})
                .forTenant(currentUser.organizationId)
                .where("status", "active")
                .paginate(1, 20)
                .get(*dbAdapter, &queryGuard, req.requestId);
```

### 2. Declarative RBAC / PBAC Policy Enforcement
```cpp
aether::auth::Policy::allow("project.update")
    .when(user.hasPermission("project.write"))
    .when(project.organizationId == user.organizationId)
    .enforce(); // Throws 403 ForbiddenException on violation
```

### 3. Consistent API Response Envelope
```json
{
  "success": true,
  "data": {
    "id": "prj_1",
    "name": "aether-core-api",
    "organization_id": "org_aether_demo",
    "status": "healthy"
  },
  "message": "Project created",
  "meta": {
    "request_id": "req_1a292c59d93_32",
    "version": "v1"
  }
}
```

---

## Repository Structure

```text
AetherCore/
├── apps/
│   ├── api-server/          # Primary C++20 REST API server (0.0.0.0:$PORT)
│   ├── worker/              # Async background job processor
│   ├── realtime-server/     # SSE / WebSocket streaming service
│   └── scheduler/           # Periodic maintenance & sync scheduler
├── packages/
│   ├── core/                # Config loader (aether.config + env) & typed exceptions
│   ├── http/                # Cross-platform HTTP/1.1 server & JSON engine
│   ├── routing/             # Pattern router & middleware chain
│   ├── database/            # SQL, NoSQL, Redis & Vector DB adapters
│   ├── orm/                 # QueryBuilder, soft deletes, pagination & N+1 QueryGuard
│   ├── auth/                # CryptoUtil, JWT TokenService & Policy engine
│   ├── security/            # CORS, RateLimiter, AuditService & PromptInjectionGuard
│   ├── ai/                  # ModelGateway, VectorStore (RAG) & ToolRegistry
│   ├── queue/               # JobQueue with async job tracking
│   ├── websocket/           # RealtimeHub & SSE formatter
│   ├── cache/               # TTL MemoryCache & CacheStore abstraction
│   ├── storage/             # Object storage metadata, MIME validation & checksums
│   ├── events/              # Thread-safe typed EventBus
│   ├── logging/             # Structured JSON Logger with request_id
│   └── testing/             # Built-in C++20 unit test framework
├── modules/                 # Domain modules: users, projects, chatbot, billing, notifications
├── frontend/
│   ├── dashboard/           # Next.js 15 App Router developer console (Vercel)
│   └── wasm/                # C++ WebAssembly module scaffold
├── database/
│   ├── migrations/          # Multi-tenant SQL schema migrations
│   └── seeders/             # Demo organization & project seeders
├── tests/
│   ├── unit/                # C++20 CTest unit test suite
│   └── integration/         # End-to-end HTTP & AI security smoke tests
├── docs/                    # Architecture, API Reference & Deployment guides
├── Dockerfile               # Multi-stage Debian bookworm C++20 image for Render
├── docker-compose.yml       # Local full-stack environment
├── render.yaml              # Render Blueprint (Infrastructure as Code)
├── CMakeLists.txt           # CMake 3.20+ build system
└── aether.config            # Platform configuration
```

---

## Quick Start

### 1. Full Stack via Docker Compose (Recommended)

```bash
git clone https://github.com/Alan2k2/AetherCore.git
cd AetherCore
cp .env.example .env
docker compose up --build
```

| Local Service | Address |
|---|---|
| C++20 API Server | `http://localhost:8080` (`GET /health`) |
| Realtime Server | `http://localhost:8081` (`GET /health`, `GET /events`) |
| PostgreSQL | `localhost:5432` |
| Redis | `localhost:6379` |
| ChromaDB | `localhost:8000` |

### 2. Build & Test C++20 Runtime Natively

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/aether-api
```

### 3. Run the Next.js 15 Dashboard

```bash
cd frontend/dashboard
npm install
NEXT_PUBLIC_API_URL=https://aether-api-p5kz.onrender.com npm run dev
```

Open `http://localhost:3000`.

---

## REST API Overview

| Method | Endpoint | Description |
|---|---|---|
| `GET` | `/health` | Container health probe (`status`, `service`, `version`) |
| `GET` | `/` | Platform metadata and endpoint discovery |
| `POST` | `/api/v1/auth/register` | Register a user and issue a signed JWT |
| `POST` | `/api/v1/auth/login` | Authenticate user (demo: `admin@aethercore.dev` / `aether123`) |
| `GET` | `/api/v1/users` | List users in the authenticated organization |
| `GET` / `POST` | `/api/v1/projects` | List or create tenant-scoped projects |
| `GET` | `/api/v1/agents` | List configured AI agents and allowed tools |
| `POST` | `/api/v1/knowledge-bases` | Index text/markdown into Vector RAG & enqueue embedding job |
| `POST` | `/api/v1/chat` | Send prompt to AI Gateway (RAG + tool calling + prompt guard) |
| `GET` | `/api/v1/chat/history` | Retrieve tenant conversation history |
| `GET` / `POST` | `/api/v1/files` | Validate and register object storage file metadata |
| `GET` / `POST` | `/api/v1/jobs` | Inspect or enqueue background worker jobs (`202 Accepted`) |
| `GET` | `/api/v1/billing` | Organization subscription plan & token/request usage |
| `GET` | `/api/v1/audit-logs` | Structured security and AI tool execution audit trail |

### Try the Live API (`curl`)

```bash
# Check health
curl -s https://aether-api-p5kz.onrender.com/health

# Query AI Gateway with live tool calling
curl -s -X POST https://aether-api-p5kz.onrender.com/api/v1/chat \
  -H "Content-Type: application/json" \
  -d '{"message":"What is the platform status?"}'
```

For full request/response schemas, see [`docs/API.md`](docs/API.md).

---

## Configuration & Environment Variables

Copy [`.env.example`](.env.example) to `.env`. Never commit secrets to version control.

| Variable | Default | Description |
|---|---|---|
| `HOST` | `0.0.0.0` | Network bind address |
| `PORT` | `8080` | HTTP port (automatically injected by Render) |
| `AETHER_ENV` | `production` | Runtime environment (`development` / `production`) |
| `JWT_SECRET` | *(required in prod)* | Secret key for signing JWT tokens |
| `CORS_ALLOWED_ORIGINS` | `*` | Allowed frontend origin(s) for CORS |
| `DATABASE_URL` | — | PostgreSQL / MySQL connection URI |
| `REDIS_URL` | — | Redis connection URI for cache & queues |
| `CHROMA_URL` | — | Vector database endpoint for RAG |
| `AI_API_KEY` | — | Upstream LLM provider API key |
| `NEXT_PUBLIC_API_URL` | — | Public Render API URL consumed by Vercel dashboard |

---

## Cloud Deployment (Render + Vercel)

### Backend on Render (Docker Blueprint)
1. Click **Deploy to Render** at the top of this README or import the repository as a Blueprint.
2. Render automatically provisions all services defined in [`render.yaml`](render.yaml) using the multi-stage Debian Bookworm [`Dockerfile`](Dockerfile) and monitors `GET /health`.

### Frontend on Vercel
1. Import this repository in Vercel with **Root Directory** set to `frontend/dashboard`.
2. Add `NEXT_PUBLIC_API_URL=https://aether-api-p5kz.onrender.com` (or your own Render URL).
3. Deploy — Vercel builds and distributes the dashboard globally on the Edge.

See [`docs/DEPLOYMENT.md`](docs/DEPLOYMENT.md) for custom domain mapping and managed database setup.

---

## Security Architecture

- **Zero frontend trust:** Every permission is re-evaluated server-side in C++20 via RBAC/PBAC policies.
- **Tenant isolation:** All queries and RAG vector lookups are strictly partitioned by `organization_id`.
- **SQL & Input safety:** Prepared statements, strict MIME/size file validation, and rate limiting per IP.
- **AI Guardrails:** Prompt-injection detection blocks malicious instructions before model execution, AI agents have zero direct database access, and every tool invocation is recorded in `/api/v1/audit-logs`.

---

## Roadmap

| Phase | Deliverables | Status |
|---|---|---|
| **Phase 1–4** | C++20 HTTP runtime, layered modules, ORM + N+1 guard, JWT auth, RBAC/PBAC, security middleware | Implemented |
| **Phase 5–6** | Background job queue, worker, scheduler, realtime SSE server, AI gateway, RAG & tool calling | Implemented |
| **Phase 7** | Next.js 15 developer dashboard on Vercel + Render Blueprint + GitHub Actions CI | Implemented |
| **Phase 8** | `aether` CLI (`aether init`, `aether dev`, `aether security:scan`) | Planned |
| **Phase 9** | C++ WebAssembly frontend modules via Emscripten | Scaffolded |
| **Phase 10** | Plugin marketplace, GraphQL gateway & enterprise SSO | Planned |

---

## Contributing & License

Contributions are welcome! Please read [`CONTRIBUTING.md`](CONTRIBUTING.md) before opening a pull request.

Licensed under the **MIT License** — see [`LICENSE`](LICENSE) for full details.
