# ==============================================================================
# AetherCore C++20 API Server — Multi-Stage Production Dockerfile (Render-ready)
# ==============================================================================
FROM gcc:13-bookworm AS builder

RUN apt-get update && apt-get install -y --no-install-recommends cmake ninja-build \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src
COPY CMakeLists.txt aether.config ./
COPY packages ./packages
COPY modules ./modules
COPY apps ./apps
COPY tests ./tests

RUN cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build --target aether-api aether-worker aether-realtime aether-scheduler aether_unit_tests \
    && ctest --test-dir build --output-on-failure

FROM debian:bookworm-slim AS runtime

RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates curl libstdc++6 \
    && rm -rf /var/lib/apt/lists/* \
    && useradd --create-home --shell /bin/bash aether

WORKDIR /app
COPY --from=builder /src/build/aether-api /app/aether-api
COPY --from=builder /src/aether.config /app/aether.config

USER aether
ENV HOST=0.0.0.0
ENV PORT=8080
EXPOSE 8080

HEALTHCHECK --interval=30s --timeout=5s --start-period=5s --retries=3 \
    CMD curl -fsS http://127.0.0.1:${PORT}/health || exit 1

CMD ["/app/aether-api"]
