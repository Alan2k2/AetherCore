# Contributing to AetherCore

We welcome contributions to the C++20 runtime, database adapters, AI engine, and Next.js dashboard!

## Development Workflow

1. Fork and create a feature branch: `git checkout -b feat/my-feature`
2. Ensure C++20 builds and all CTest unit tests pass:
   ```bash
   cmake -B build && cmake --build build && ctest --test-dir build --output-on-failure
   ```
3. Ensure the Next.js dashboard builds cleanly:
   ```bash
   cd frontend/dashboard && npm run build
   ```
4. Follow the strict layered architecture (`Controller -> Service -> Repository -> ORM`) and ensure all queries include tenant isolation (`organization_id`).
5. Open a Pull Request — GitHub Actions CI will verify C++ compilation, unit tests, integration smoke tests, frontend build, and Docker image build.
