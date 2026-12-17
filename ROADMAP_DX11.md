# D3D11 Backend — Technical Roadmap

## Objective

Add an optional Direct3D 11 renderer to Unleashed Recompiled while preserving the existing D3D12 and Vulkan backends. The game/recompiler logic must remain backend-agnostic. D3D11 support is a separate rendering path, not a claim that the existing D3D12 implementation can be mechanically downgraded.

This roadmap is based on the current repository layout and the existing Plume/XenosRecomp integration. It is a staged engineering plan; completion of a phase requires the validation criteria below.

## Repository topology and constraints

- `UnleashedRecomp` owns the application integration, including `UnleashedRecomp/gpu/video.cpp`.
- `tools/XenosRecomp` is a Git submodule whose URL in `.gitmodules` now points to `HakimDev-tech/XenosRecomp`; its current gitlink commit was verified to exist in that fork.
- `thirdparty/plume` is a Git submodule whose URL in `.gitmodules` now points to `HakimDev-tech/plume`; its current gitlink commit was verified to exist in that fork. Plume source changes must be committed in that repository, then the parent gitlink updated when needed.
- Existing shader cache data includes backend-specific DXIL and SPIR-V payloads. A D3D11 implementation must add DXBC without removing or invalidating existing caches.
- The current renderer uses Plume abstractions for queues, command lists, synchronization, descriptors, resources, framebuffers, pipelines and swapchains. A D3D11 backend must satisfy the actual interface contracts rather than only expose a device and swapchain.

## Design principles

1. Keep D3D12 and Vulkan behavior unchanged unless a shared abstraction is demonstrably required.
2. Select the backend explicitly; do not expand the existing `g_vulkan` boolean into ambiguous three-way logic.
3. Keep platform-specific D3D11 code behind Windows-only build guards and feature definitions.
4. Treat shader translation, resource binding, Xbox 360 texture layouts, synchronization and render-target semantics as first-class compatibility work.
5. Do not claim runtime compatibility or performance until tested on real hardware and representative game scenes.
6. Prefer small, reviewable commits with build/test evidence at each stage.

## Phase 0 — Baseline and interface audit

- Record the exact Plume submodule revision and inspect its public render-interface headers and D3D12 implementation.
- Map every renderer selection branch and every use of backend-specific behavior in `video.cpp`.
- Trace XenosRecomp shader generation, generated HLSL, DXIL/SPIR-V cache layout, shader metadata and build-time generation.
- Inventory resource formats, texture upload paths, render-target/depth behavior, MSAA resolve paths, descriptor indexing, synchronization and pipeline state.
- Establish Windows build prerequisites and a reproducible baseline build for the upstream backends.

**Exit criteria:** a checked-in compatibility matrix and an implementation design that identifies required Plume interface methods, XenosRecomp changes, cache format changes and unsupported SM5 constructs. No renderer behavior changes in this phase.

## Phase 1 — Backend scaffolding and explicit selection

- Define an explicit backend enum and centralize backend selection while preserving current D3D12/Vulkan defaults and behavior.
- Add D3D11 feature/build configuration only where it can be compiled safely.
- Define the D3D11 backend boundary and lifecycle contract against the real Plume interfaces.
- Resolve repository topology before implementing Plume code: create/use a writable Plume fork, then update the parent submodule pointer only after its backend implementation is coherent.
- Add compile-time guards and diagnostics for unsupported platform/configuration combinations.

**Exit criteria:** existing backends still configure/build; D3D11 selection fails clearly and safely until its implementation is available; no fake-success path or empty backend presented as functional.

## Phase 2 — Plume D3D11 device and presentation

- Implement the complete required Plume D3D11 interface surface: device, command queue/list semantics, swapchain, synchronization, resource creation/views, descriptors/bindings, framebuffers, samplers, shaders and graphics pipelines as required by the application.
- Map Plume resource and pipeline abstractions to D3D11.1/feature-level capabilities with explicit capability reporting.
- Implement resize, present, device-lost/error handling, window integration and debug-layer support.
- Define safe handling for resource hazards and D3D11 immediate/deferred context constraints.

**Exit criteria:** a deterministic clear/present test, resize test, synchronization test and resource lifetime test on supported Windows hardware; validation-layer/debug-layer output is clean for the tested path.

## Phase 3 — Shader toolchain and DXBC cache

- Add an SM5-compatible HLSL output path in XenosRecomp, preserving current HLSL/DXIL/SPIR-V generation.
- Compile vertex and pixel shaders to DXBC using the Windows shader compiler (`D3DCompile`, shader model 5 profiles) at build/cache-generation time where practical.
- Add a versioned DXBC cache section and metadata; retain existing DXIL and SPIR-V cache entries.
- Replace unsupported SM6/Vulkan-only constructs, including descriptor indexing and Vulkan-specific raw-buffer operations, with explicit SM5-compatible equivalents.
- Design bounded register assignments and constant/resource binding layouts. Do not assume D3D12 bindless descriptor heaps or root signatures map directly to D3D11.
- Validate shader reflection, constant-buffer packing, resource slots and shader linkage.

**Exit criteria:** representative vertex/pixel shader corpus compiles to DXBC and passes reflection/layout checks; cache versioning and fallback behavior are tested.

## Phase 4 — Game rendering feature parity

- Implement vertex/index/constant buffers, textures, views, samplers and upload/readback paths.
- Translate Xbox 360 texture formats, tiled/swizzled layouts, packed formats and endian-sensitive data correctly.
- Implement render-target/depth-stencil binding, MRT, depth behavior, blend/rasterizer state, viewport/scissor and MSAA resolve paths.
- Handle SRV/RTV/DSV conflicts and resource transitions/hazards explicitly.
- Port utility shaders and UI/movie paths required to reach the game.
- Preserve the existing guest-facing resource semantics and avoid changes to game logic.

**Exit criteria:** deterministic image comparisons and functional tests for UI, movies, menus, representative effects, depth, MRT and MSAA; no unexplained rendering corruption.

## Phase 5 — Compatibility, diagnostics and performance

- Test on multiple D3D11 feature levels and vendor drivers; record unsupported capabilities rather than silently assuming them.
- Capture and inspect representative frames with RenderDoc or equivalent tooling.
- Profile CPU submission, shader compilation, upload bandwidth, GPU time and synchronization stalls.
- Evaluate the Intel HD Graphics 4400 separately. Its age and feature/driver limitations make compatibility and performance uncertain; do not promise 720p/20–30 FPS before measurement.
- Add regression tests and document known limitations and fallback behavior.

**Exit criteria:** reproducible test matrix, documented known issues, no critical validation errors, and measured performance data for each tested GPU/driver combination.

## Phase 6 — Release hardening

- Verify clean configure/build from a fresh checkout including submodules.
- Verify D3D11 runtime startup, resize, present, shutdown/restart and device failure behavior.
- Verify D3D12 and Vulkan regression paths.
- Document required Windows SDK/compiler/runtime components, supported feature levels, shader cache generation and troubleshooting.
- Prepare a release candidate only after the compatibility and regression matrix is complete.

**Exit criteria:** reproducible clean build and runtime validation on explicitly listed supported hardware; all known limitations documented.

## Explicit non-goals

- No changes to game logic, static recompilation output or guest executable behavior.
- No removal of D3D12 or Vulkan.
- No claim of universal D3D11 compatibility.
- No guaranteed performance target on Intel HD 4400 or any other GPU without measurements.
- No treating stubs, successful compilation, or a clear/present demo as full game-rendering support.

## Current status

- [x] Forks of UnleashedRecomp and XenosRecomp are available under `HakimDev-tech`.
- [x] Plume writable fork created; `.gitmodules` now points both Plume and XenosRecomp to the user's forks, with current gitlink commits verified.
- [ ] Phase 0 interface and compatibility audit completed (RHI surface and initial shader/cache constraints are documented; repository-wide call-site, guest format, tiled texture and depth/MSAA compatibility inventory remains).
- [x] Phase 1 started: explicit `GraphicsBackend` enum added in `video.cpp`; existing Vulkan/D3D12 selection paths migrated from the `g_vulkan` boolean.
- [ ] Phase 1 complete: the backend enum and build guards exist, but explicit D3D11 selection/fallback is intentionally not wired until the game shader corpus and full application build are validated.
- [x] Plume D3D11 core has Windows MSVC/WARP CI coverage: offscreen clear, bindless remapping (main/gamma/copy/ImGui), COPY-queue buffer/texture transfers and timestamp query results pass on windows-latest (Plume run 50037052489). The DXGI HWND branch is skipped by this headless runner.
- [ ] Real DXGI presentation/resize, device-loss handling, debug-layer validation and real-GPU testing remain unverified.
- [x] Published `D3D11_BACKEND_AUDIT.md` and `D3D11_RHI_MAPPING.md` with the initial backend audit, mandatory interface surface, D3D11 translation strategy and shader-toolchain constraints.
- [x] Plume offscreen D3D11 WARP runtime smoke passes on Windows (latest successful run `50041592343`): graphics clear, descriptor remapping, COPY queue transfers, upload-buffer snapshots across multiple deferred command lists, and timestamp queries. This is not a game-startup test; real DXGI HWND presentation/resize and real-GPU validation remain pending.
- [x] Plume D3D11 native bootstrap primitives are present in the fork: hardware-adapter/device creation, native DXGI swapchain, and D3D11 event-query synchronization (`D3D11EventSync`).
- [x] Shared Plume shader-format enum now distinguishes `DXBC` from `DXIL`; this is an API contract change only, not a DXBC compiler or cache implementation.
- [x] `D3D11EventSync` is now wired into the initial Plume `D3D11CommandQueue` implementation for event-query waits/signals and fence completion; waits are CPU-side, not GPU queue-side.
- [x] `D3D11RenderSwapChain` now implements `RenderSwapChain` over the native DXGI swapchain, including acquire/present/resize and backbuffer texture exposure.
- [x] Re-inspected the live Plume RHI contract and D3D12 reference declarations: the D3D12 implementation is centralized in `plume_d3d12.h/.cpp` (not separate command-list/queue source files); `RenderCommandList` has a broad pure-virtual surface covering graphics, compute, ray tracing, copies/resolves, AS builds, barriers and queries.
- [x] Confirmed the D3D11 event-query helper is only a synchronization primitive: it does not provide command recording, queue submission, cross-queue GPU waits, or `RenderCommandQueue` integration.
- [x] Initial command execution uses one D3D11 deferred context per command list, `FinishCommandList(FALSE)`, and serialized `ExecuteCommandList` submission. Unsupported pure-virtual operations invalidate the list and are rejected by the queue.
- [x] Initial `D3D11CommandQueue` / `D3D11CommandList` pair added to Plume with explicit lifecycle, deferred-context ownership, list validation, and event-query completion semantics.
- [x] D3D11 queue supports serialized `DIRECT` and `COPY` queues backed by deferred contexts; `COMPUTE` remains unavailable. Graphics pipeline/resource binding and draw commands are implemented. Upload buffers are flushed into the owning deferred context at command-list finalization to preserve per-list WRITE_DISCARD snapshots.
- [x] `D3D11CommandQueue::createSwapChain` creates the `D3D11RenderSwapChain` RHI wrapper.
- [x] Plume now contains a first `D3D11RenderInterface` / `D3D11RenderDevice` factory for explicit DXBC backend construction, with conservative capabilities and explicit failure for unimplemented device factories.
- [x] Plume D3D11 resource wrappers added: buffers (DEFAULT/UPLOAD/READBACK), 1D/2D/3D textures, texture views, framebuffer attachments, samplers, finite descriptor sets, and DXBC container validation/storage.
- [x] Plume D3D11 graphics pipeline added: VS/GS/PS object creation from DXBC, input layout, rasterizer, blend and depth-stencil state objects, pipeline-layout validation, and per-stage register collision checks for SM5 (no register spaces).
- [x] D3D11 command lists now bind graphics pipelines, push-constant CBVs, CBV/SRV/sampler descriptor entries, root CBVs, vertex/index buffers, viewports/scissors and framebuffers; draw and color/depth-stencil clear calls are implemented with argument, range, ownership and state validation.
- [x] D3D11 raw byte-address SRV descriptors are supported. Buffer/texture copy operations and color MSAA resolves are implemented; timestamp query pools use D3D11 timestamp/disjoint queries. Structured/formatted buffers, UAV/read-write descriptors, compute/ray tracing, custom pools, dynamic depth bias and capture remain explicitly unavailable.
- [x] Added `.github/workflows/d3d11-windows.yml` to configure and compile the Plume target with MSVC on Windows for D3D11 changes.
- [x] `D3D11CommandQueue::createSwapChain` creates the `D3D11RenderSwapChain` RHI wrapper.
- [x] XenosRecomp has a Windows `D3DCompile` SM5/DXBC path and emits a separate compressed DXBC shader-cache section; per-shader specialization flags are compiled as constants. Full corpus compilation is still being validated.
- [x] Plume D3D11 implementation builds and passes the WARP smoke executable on `windows-latest` (latest run `50041592343`, commit `21657135b6cd486bc001b01c0aa99efceb370ffe`). Coverage includes offscreen rendering, bindless CPU remapping, COPY-queue buffer/texture transfers, readback verification, deferred upload snapshots and timestamp queries. The DXGI HWND swapchain branch is skipped by the headless runner.


## D3D11 swapchain and DXBC work (2026-12-17)

- Added a D3D11RenderSwapChain RHI wrapper over D3D11NativeSwapChain.
- DXGI backbuffers are exposed as D3D11Texture resources, with a dedicated external-texture wrapping constructor.
- Implemented acquireTexture, present with CPU-side event-query waits, wait, resize detection/recreation, VSync control, dimensions, and texture access.
- Connected D3D11CommandQueue::createSwapChain to the RHI wrapper.
- Resize now clears immediate-context bindings before ResizeBuffers, avoiding references held by bound pipeline state.
- Added opt-in Plume target PLUME_BUILD_D3D11_SMOKE_TEST and tests/d3d11_swapchain_smoke.cpp for clear -> present -> resize -> clear -> present.
- Added a Windows-only DxcCompiler::compileDxbc entry point using D3DCompile with vs_5_0 / ps_5_0; enabled the d3dcompiler link and XENOS_RECOMP_DXBC option in XenosRecomp.
- DXBC cache emission, metadata, and runtime lookup/decompression are implemented in the follow-up below. Built-in shader variants are generated separately; backend activation remains blocked by incomplete end-to-end validation.
- [x] Windows MSVC build and WARP smoke passed for offscreen clear, descriptor remapping, COPY queue transfers and timestamp queries. The hidden-HWND DXGI branch skipped because the hosted runner had no usable swapchain session; real presentation and resize remain unverified.


## DXBC cache generation follow-up (2026-12-17)

- XenosRecomp now compiles each recompiled shader to SM5 bytecode when XENOS_RECOMP_DXBC is enabled.
- The DXBC path rewrites Vulkan/DXIL register spaces into D3D11 register slots: 2D textures t0-t15, 3D textures t16-t31, cube textures t32-t47, samplers s0-s15, and constant buffers in the b-register namespace.
- Unbounded descriptor arrays are converted to fixed 16-element arrays for the current Unleashed descriptor model.
- Added the SM5 select overloads used by generated HLSL and removed the remaining 64-bit shift in the shared HLSL helper.
- XenosRecomp emits a separate DxbcShaderCacheEntry table and compressed g_compressedDxbcCache blob. Existing DXIL and SPIR-V cache entry layouts and compressed blobs are left untouched.
- DXBC compilation failures now stop cache generation and report the offending guest shader hash rather than silently generating an incomplete cache.
- [x] Extended `UnleashedRecompLib/shader/shader_cache.h` with a separate `DxbcShaderCacheEntry` table and independent compressed-DXBC blob declarations. DXIL/SPIR-V entry layouts and declarations are unchanged.
- [x] Updated XenosRecomp's generated cache source to use the shared DXBC entry type rather than redeclaring it in the generated translation unit.
- [x] Added idempotent, one-time DXBC Zstandard decompression in `video.cpp`; the decompressed buffer remains resident for the device lifetime. CMake defines `UNLEASHED_RECOMP_DXBC_CACHE` only when the Windows XenosRecomp DXBC generator is enabled, preventing unresolved DXBC cache symbols on other configurations.
- [x] Added hash-based lookup over the sorted DXBC table and bytecode extraction by offset/size. D3D11 shader creation now calls `RenderDevice::createShader(..., RenderShaderFormat::DXBC)`, which reaches Plume's `D3D11Shader` validation/storage path.
- [x] `GetOrLinkShader` routes to DXBC only when `GraphicsBackend::D3D11` is active. Vulkan continues using SPIR-V decode; D3D12 continues using DXIL and its existing specialization-linking path.
- NOT YET COMPLETE: D3D11 backend factory selection is not wired into `CreateHostDevice`. The previously identified startup blockers are now implemented in Plume: COPY queue creation, buffer/texture copies, color resolves, texture/sampler boundless descriptor layouts, and timestamp query pools. Remaining blockers are full XenosRecomp DXBC corpus validation, full Unleashed Windows application build/startup, DXGI presentation/resize validation, and remaining game-path compatibility gaps.
- VALIDATION PENDING: DXBC generation and runtime decompression/lookup have not been built or executed with MSVC/WARP. The SM5 compatibility transform is a first pass and must be validated against the full game shader corpus; some shader constructs may still require translation.


## Built-in DXBC shader variants (2026-12-17)

- [x] Added `tools/dxbc_shader_compiler.cpp`, a Windows-only SM5 compiler for built-in HLSL. It preprocesses local includes, applies the current register-space/descriptor-array compatibility rewrites, invokes `D3DCompile`, and emits a C++ bytecode header.
- [x] Added CMake generation rules for a DXBC header alongside every built-in SPIR-V shader on Windows. Existing SPIR-V and DXIL generation commands remain unchanged.
- [x] Updated `CREATE_SHADER` so built-in shaders select DXBC only when the active backend is D3D11; Vulkan remains SPIR-V and D3D12 remains DXIL.
- [x] Added a local `D3D11RenderInterface` construction wrapper in `video.cpp`.
- NOT YET COMPLETE: the wrapper is deliberately not added to the backend candidate list. The former COPY-queue, copy/resolve and boundless-layout startup blockers have been implemented in Plume, but end-to-end compatibility is not yet proven. Full shader compilation, actual runtime descriptor binding, application startup, DXGI presentation and real-GPU validation are still required.
- VALIDATION IN PROGRESS: the built-in SM5 compiler and XenosRecomp generator both build with MSVC. FXC compilation has reached the shader body and exposed source-level SM5 incompatibilities; two were corrected (`texture` identifier and `or()` intrinsic). The latest CI run is compiling the full 23-shader set; its result is pending.
- [x] Plume WARP smoke exercises the main/gamma/copy/ImGui remapping paths, COPY queue transfers/readback and upload snapshots; DXGI swapchain creation/present/resize is not validated on the hosted runner.
- [ ] Full XenosRecomp shader corpus DXBC generation, runtime cache loading, full Unleashed Windows build, and game startup remain pending. D3D11 is still not a selectable game backend; Vulkan/D3D12 startup selection is unchanged.


## Timestamp query pool implementation (2026-12-17)

- [x] Added a D3D11 timestamp query pool using one `D3D11_QUERY_TIMESTAMP` per result and a `D3D11_QUERY_TIMESTAMP_DISJOINT` interval.
- [x] `resetQueryPool` begins the disjoint interval on the deferred context; `writeTimestamp` records timestamps and closes the interval after the requested range has been written.
- [x] `queryResults` reads results from the immediate context and converts GPU ticks to nanoseconds using the disjoint query frequency, matching the D3D12 profiler's result units.
- [x] Extended the standalone swapchain smoke test to validate two ordered timestamp results across clear/present and resize passes.
- [x] Windows MSVC/WARP smoke passes two timestamp writes and checks that at least one result is non-zero after the fence wait.
- [x] COPY queue creation and basic buffer/texture transfer smoke coverage are also passing on WARP.
