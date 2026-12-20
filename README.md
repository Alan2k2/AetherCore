# AetherCore

> **AI-Native Application Platform built around a high-performance C++20 runtime.**

[![CI](https://github.com/Alan2k2/AetherCore/actions/workflows/ci.yml/badge.svg)](https://github.com/Alan2k2/AetherCore/actions/workflows/ci.yml)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)](CMakeLists.txt)
[![Next.js](https://img.shields.io/badge/Frontend-Next.js%2015-000000?logo=nextdotjs&logoColor=white)](frontend/dashboard)
[![License: MIT](https://img.shields.io/badge/License-MIT-emerald.svg)](LICENSE)

[![Deploy to Render](https://render.com/images/deploy-to-render-button.svg)](https://render.com/deploy?repo=https://github.com/Alan2k2/AetherCore)
[![Deploy with Vercel](https://vercel.com/button)](https://vercel.com/new/clone?repository-url=https://github.com/Alan2k2/AetherCore&root-directory=frontend/dashboard)

### Live Production Deployments

- **Frontend Dashboard (Vercel):** https://dashboard-two-ashy-76ox9cbj3a.vercel.app
- **C++20 API Server (Render):** https://aether-api-p5kz.onrender.com ([`/health`](https://aether-api-p5kz.onrender.com/health))

---

## Overview

**AetherCore** unifies backend APIs, AI agents & RAG, multi-tenant authentication, automatic N+1 query prevention, real-time streaming, background workers, and modern developer dashboards into a single cohesive platform:

- **Vercel** hosts the Next.js developer dashboard, admin console, documentation, and WebAssembly assets.
- **Render** hosts the Dockerized C++20 backend runtime (`aether-api`, `aether-worker`, `aether-realtime`, `aether-scheduler`) binding to `0.0.0.0:$PORT` with `/health` probes.
- **Managed Databases** power relational storage (PostgreSQL / MySQL), caching & queues (Redis), and semantic vector search (ChromaDB).

```mermaid
flowchart TD
    U["User / Client"]
    V["Vercel Frontend (Next.js 15)"]
    G["API Gateway & Security Middleware"]
    A["C++20 Application Runtime (Render)"]
    AI["AI Engine (Gateway, RAG, Tools, Policy)"]
    DB["ORM + N+1 Guard + DB Adapters"]
    Q["Queue & Background Workers"]
    R["Realtime Server (SSE / WS)"]
    O["Structured JSON Logs & Audit Trail"]

    U --> V
    V --> G
    G --> A
    A --> AI
    A --> DB
    A --> Q
    A --> R
    A --> O
```

---

## Key Capabilities

| Layer | Highlights |
|---|---|
| **C++20 Core Runtime** | Zero-external-dependency HTTP/1.1 server, JSON codec, pattern router, middleware pipeline, graceful shutdown |
| **Strict Layered Design** | `Middleware -> Controller -> Service -> Repository -> ORM -> Database Adapter` |
| **Automatic N+1 Prevention** | `orm::QueryGuard` tracks repeated relationship lookups per request, logs slow queries, and throws in `strict_mode` |
| **Multi-Database Adapters** | Pluggable `PostgreSQLAdapter`, `MySQLAdapter`, `SQLiteAdapter`, `MongoDBAdapter`, `RedisAdapter`, `ChromaDBAdapter` |
| **Multi-Tenant Security** | JWT auth, RBAC/PBAC `Policy::allow(...)`, `organization_id` tenant scoping, CORS, rate limiting, audit logging |
| **AI Engine & Guardrails** | Unified Model Gateway, tenant-isolated Vector RAG, permission-checked Tool Registry, prompt-injection detection |
| **Developer Dashboard** | Next.js 15 + Tailwind CSS console for Projects, AI Chat & RAG testing, Auth/RBAC, Audit Logs & Docs |
| **Production DevOps** | Multi-stage Dockerfiles, `render.yaml` Blueprint, `docker-compose.yml`, GitHub Actions CI |

---

## Project Structure

```text
AetherCore/
├── apps/
│   ├── api-server/          # Primary C++20 HTTP API server (0.0.0.0:$PORT)
│   ├── worker/              # Async background job worker
│   ├── realtime-server/     # SSE / WebSocket realtime server
│   └── scheduler/           # Periodic cron/maintenance scheduler
├── packages/
│   ├── core/                # Config loader (aether.config + env) & exceptions
│   ├── http/                # Cross-platform HTTP/1.1 server & JSON engine
│   ├── routing/             # Path-parameter router & middleware chain
│   ├── database/            # SQL / NoSQL / Redis / Vector database adapters
│   ├── orm/                 # QueryBuilder, soft deletes, pagination, N+1 QueryGuard
│   ├── auth/                # Password hashing, JWT TokenService, RBAC/PBAC Policy
│   ├── security/            # CORS, RateLimiter, AuditService, PromptInjectionGuard
│   ├── ai/                  # ModelGateway, VectorStore (RAG), ToolRegistry
│   ├── queue/               # JobQueue with async job_id tracking
│   ├── websocket/           # RealtimeHub & SSE stream formatting
│   ├── cache/               # TTL MemoryCache & CacheStore interface
│   ├── storage/             # Object storage metadata, MIME validation, checksums
│   ├── events/              # Thread-safe EventBus
│   ├── logging/             # Structured JSON Logger with request_id
│   └── testing/             # Built-in C++20 unit test framework
├── modules/
│   ├── users/               # Auth & user management (Controller/Service/Repo)
│   ├── projects/            # Multi-tenant projects & API keys
│   ├── chatbot/             # AI chat, RAG knowledge ingestion & agents
│   ├── billing/             # Usage & subscription summary
│   └── notifications/       # Platform notifications
├── frontend/
│   ├── dashboard/           # Next.js 15 App Router dashboard (Vercel)
│   └── wasm/                # C++ WebAssembly module scaffold
├── database/
│   ├── migrations/          # Multi-tenant SQL schema migrations
│   └── seeders/             # Demo organization & project seeders
├── tests/
│   ├── unit/                # C++20 unit tests (CTest)
│   └── integration/         # End-to-end HTTP & AI security smoke tests
├── docs/
│   ├── ARCHITECTURE.md      # Deep-dive system architecture
│   ├── API.md               # Complete REST API v1 reference
│   └── DEPLOYMENT.md        # Render + Vercel production deployment guide
├── Dockerfile               # Render production multi-stage C++20 image
├── docker-compose.yml       # Full local stack (API, workers, Postgres, Redis, Chroma)
├── render.yaml              # Render Blueprint (Infrastructure as Code)
├── CMakeLists.txt           # CMake 3.20+ build system
└── aether.config            # Platform configuration
```

---

## Quick Start

### 1. Run with Docker Compose (Full Stack)

```bash
cp .env.example .env
docker compose up --build
```

Services started locally:
- **C++ API Server:** `http://localhost:8080` (`GET /health`)
- **Realtime Server:** `http://localhost:8081` (`GET /health`, `GET /events`)
- **PostgreSQL:** `localhost:5432`
- **Redis:** `localhost:6379`
- **ChromaDB:** `localhost:8000`

### 2. Build & Test C++20 Runtime Natively

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/aether-api
```

### 3. Run the Next.js Dashboard

```bash
cd frontend/dashboard
npm install
NEXT_PUBLIC_API_URL=http://localhost:8080 npm run dev
```

Open `http://localhost:3000`.

---

## Deployment

### Render (C++20 Backend)

1. Click **Deploy to Render** above or connect `https://github.com/Alan2k2/AetherCore` as a Render Blueprint.
2. Render automatically reads [`render.yaml`](render.yaml), builds [`Dockerfile`](Dockerfile), binds `aether-api` to `0.0.0.0:$PORT`, and verifies `/health`.

### Vercel (Next.js Dashboard)

1. Import this repository in Vercel with **Root Directory** set to `frontend/dashboard`.
2. Add environment variables:
   ```env
   NEXT_PUBLIC_API_URL=https://aether-api.onrender.com
   NEXT_PUBLIC_WS_URL=wss://aether-realtime.onrender.com
   ```
3. Deploy — Vercel builds and distributes the dashboard globally.

See [`docs/DEPLOYMENT.md`](docs/DEPLOYMENT.md) for custom domains, managed databases, and environment secrets.

---

## Documentation

- [Architecture Guide](docs/ARCHITECTURE.md)
- [REST API v1 Reference](docs/API.md)
- [Deployment Guide (Render + Vercel)](docs/DEPLOYMENT.md)
- [Contributing Guidelines](CONTRIBUTING.md)

---

## License

MIT License — see [LICENSE](LICENSE) for details.
