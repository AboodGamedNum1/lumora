# PROJECT_STATE

> Current state of the project. Every session starts by reading this file and the ADR log (`docs/adr/`), and ends by updating it.

last_completed_milestone: M2
last_updated: 2026-12-02

## Current milestone
M3, Scene format and packer (M0, M1 and M2 are done). Exit criteria: see `docs/milestones.md`; status table in `PLAN.md`.

## Done
- 2026-12-02: 91 pure math, combinatorics and graph modules deleted by owner decision (merged dd4d87f, PR #185, 14 of 14 checks green on the exact head), with their tests and docs pages; none had a consumer in the engine and no optional target was created. Libraries are the default for components from here on, and a thin wrapper in front of a library is allowed only while it holds policy of ours (see `docs/coding-standards.md`).
- 2026-12-02: package importer merged (b3c1732, PR #192, 14 of 14 checks green on the exact head 45de805): the audit, the manifest read, the extraction plan and the write with a free-space check, cleanup on cancel or failure, twelve test cases and 79 assertions. Peak memory is the largest entry's uncompressed size, a limit we accept; entry CRCs are not verified and the zlib follow-up owns that check.
- 2026-12-02: CRC duplication recorded for the zlib work: core/checksum holds the only tested CRC-32 and Adler-32 and has no caller, while core/scene/zip_store.cpp, core/image/png.cpp and core/package/zip_audit.cpp each carry their own. The zlib pull request swaps all four and the importer's deferred entry-CRC check.
- 2026-12-02: KTX-Software build wiring merged (6e60ac8, PR #195, 14 of 14 checks green on the exact head): pinned tarball by sha256, read-only library, C enabled for the dependency. The fetch adds about 1.5 to 4 minutes per job, measured against the same jobs before it.
- 2026-12-02: per-target golden output folders merged (3f8e9cb, PR #193, 14 of 14 checks green on the exact head).
- 2026-12-02: test speed budgets removed, three hang ceilings kept (5ab7739, PR #194, 14 of 14 checks green on the exact head).
- 2026-12-02: one test helper for the module test directories and CMake presets merged (2dceb3b, PR #186).
- 2026-12-02: the packer's usage exits with 64, so 2 stays free for a bad entry (d0c5e7f, PR #191).
- M2 exit criteria met, CI-verified in https://github.com/Captain3BoOd/lumora/actions/runs/45658378405 (commit 2c3853c): the wallpaper service runs in its own process on the API 29, 34 and 36 emulators, draws through the RHI GLES window surface at the frame cap, crash-loop breaker, flavors, Direct Boot rule and AAB path. Software evidence only. Caveats in PLAN.md section 5b.
- M1 exit criteria met, CI-verified in https://github.com/Captain3BoOd/lumora/actions/runs/45639527288 (commit 0c78fcc): Vulkan on lavapipe (Linux and Windows), GLES on llvmpipe and on the API 29 emulator, D3D12 on WARP, golden images per renderer, CodeQL. Carry-over is in PLAN.md section 6.
- M1 step 4: golden-image harness with tolerance and a lavapipe triangle baseline, https://github.com/Captain3BoOd/lumora/actions/runs/45590514447.
- M1 step 3: Vulkan command recording, render pass, pipeline, pixel-checked triangle on lavapipe, validation layer asserted active, https://github.com/Captain3BoOd/lumora/actions/runs/45587423739.
- M1 step 2: Vulkan backend first slice (device, validation, buffers, textures) CI-verified on lavapipe, https://github.com/Captain3BoOd/lumora/actions/runs/45573393813.
- M1 step 1: RHI interface, Null backend and tests; WARP D3D12 spike worked (WARP software evidence), https://github.com/Captain3BoOd/lumora/actions/runs/45570530990.
- M0 exit criteria met, CI-verified in https://github.com/Captain3BoOd/lumora/actions/runs/45568499611 (commit 8b14281): Linux build, tests, ASan and UBSan green; Windows build and editor smoke test green (no GPU); Android release APK builds with ABI set exactly arm64-v8a and 16 KB alignment checked; API 29 x86_64 emulator boots and runs one instrumented test (KVM works on ubuntu-24.04 hosted runners).
- Secret scan, Dependabot, shared test entry point, docs check in CI.

## In flight
- M3 starting.
- M1: D3D12 backend first slice on WARP with DXIL test shaders and a triangle golden image (WARP software evidence, CI-verified).
- M1: GLES backend first slice on Mesa llvmpipe with a triangle golden image (CI-verified software evidence); CodeQL workflow green.
- M0 carry-over (not exit criteria): WARP and software-Vulkan spike, GNOME spike start, DXC and glslang pins, CodeQL, feature-test header check, version drift failure, branch protection (owner repository setting).

## Known failures
- Maven Central occasionally rate-limits hosted runners (HTTP 429); Gradle jobs cache and retry.
- ASan job runs with leak detection off (third-party llvmpipe allocations).

## Next five tasks
1. M3: scene.json and manifest spec, loader.
2. M3: packer CLI with checksums and round-trip tests (package policy and JSON limits modules are with a contributor).
3. M3S: 2D parallax vertical slice.
4. M1 and M2 carry-over: SPIRV-Cross path for GLES, nested-shell GNOME spike run, Vulkan feature gaps, on-screen fps overlay.
5. MW and ML planning stays as in PLAN.md.

## Where CI logs and artifacts live
https://github.com/Captain3BoOd/lumora/actions

## Resource rule
Since 2026-12-01 the whole project may use libm, floating point, heap allocation and tables (Windows and Android targets). See `docs/coding-standards.md`.

## Evidence labels in use
CI-verified, WARP software evidence, owner-hardware-verified. Never claim hardware evidence that has not been run on the owner's device.

## Decisions pending with the owner
None open. The library list was approved by the owner on 2026-12-02 and the drill-module question is closed by the deletion above.
