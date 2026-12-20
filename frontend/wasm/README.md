# AetherCore WebAssembly Module (Phase 9 Scaffold)

This directory hosts C++20 modules compiled to WebAssembly via Emscripten for client-side execution on Vercel (e.g., local JSON schema validation, syntax verification, and cryptographic checksums).

```bash
emcc src/checksum.cpp -O3 -s WASM=1 -s EXPORTED_FUNCTIONS='["_aether_checksum"]' -o dist/aether_wasm.js
```
