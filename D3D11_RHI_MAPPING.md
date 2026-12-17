# D3D11 RHI Mapping and Implementation Plan

Status: design audit; no D3D11 runtime implementation is claimed by this document.

## Scope and evidence

This mapping is based on the current fork revisions of:
- `plume_render_interface.h`
- `plume_render_interface_types.h`
- `plume_d3d12.h`
- `plume/CMakeLists.txt`
- `UnleashedRecomp/gpu/video.cpp`
- `UnleashedRecomp/CMakeLists.txt`
- `tools/XenosRecomp/XenosRecomp/CMakeLists.txt`

The source-level usage counts below are for `UnleashedRecomp/gpu/video.cpp` only. They are not a repository-wide proof that a feature is unused. A repository-wide call-site scan remains a Phase 0 exit criterion.

## Mandatory Plume interface surface

A concrete D3D11 device must implement every pure virtual member inherited from `RenderDevice`, not merely the methods currently obvious in the video renderer:

- Descriptor sets, shaders, samplers, compute and graphics pipelines, command queues.
- Buffers, textures, pools, pipeline layouts, fences, semaphores, framebuffers and query pools.
- Acceleration-structure creation and the three AS/SBT information builders.
- Capabilities, device description, sample-count queries and capture hooks.

A D3D11 command list must implement every pure virtual member inherited from `RenderCommandList`:

- Recording lifecycle and resource barriers.
- Dispatch and ray tracing entry points.
- Draw and indexed draw.
- Pipeline/layout, push constants, descriptor sets and graphics root descriptors.
- Index/vertex buffers, viewports, scissors, framebuffer and depth bias.
- Color/depth clears, buffer/texture copies and resolves.
- AS builds, D3D12-only discard hook, query reset and timestamp writes.

Other mandatory objects include the swap chain, command queue, buffers and formatted views, textures and texture views, descriptor sets, pipeline/layout, shader, sampler, framebuffer, query pool, command fence and command semaphore.

The interface is intentionally backend-neutral but contains explicit D3D12-era concepts (root descriptors, push constants, descriptor-set indexing, AS/SBT and discard). D3D11 must implement the contract without pretending these concepts map one-to-one to D3D11.

## D3D11 translation decisions

| Plume concept | D3D11 implementation strategy | Constraint / rejection condition |
|---|---|---|
| Device / adapter | `IDXGIFactory1/2`, `IDXGIAdapter1`, `D3D11CreateDevice` | Enumerate adapters and validate feature level; do not require D3D12 Agility SDK. |
| Graphics queue | Immediate context; serialized submission | D3D11 has no independent graphics/compute command queues. Reject unsupported queue types or map only where semantics remain valid. |
| Command list | Deferred context + command list where safe; immediate-context fallback if ordering is explicit | Do not emulate D3D12 barriers or queue synchronization with no-op methods. |
| Swap chain | `IDXGISwapChain1/2`, flip-model where supported | Handle HWND resize, occlusion, device removed, present interval and back-buffer lifetime. |
| Buffer / texture | `ID3D11Buffer`, `ID3D11Texture*` and explicit usage/bind flags | Validate combinations and resource sizes; no fake GPU virtual addresses. |
| Device address / root descriptor | No native equivalent | Implement only through a documented emulation/binding path; otherwise report unsupported capability and reject the operation. |
| Descriptor set | CPU-side binding records applied to VS/PS/GS/HS/DS/CS slots | Enforce D3D11 slot limits, stage visibility, resource hazards and descriptor type compatibility. |
| Push constants | Small dynamic constant buffers, aligned to D3D11 requirements | Respect per-stage constant-buffer slots and update frequency. |
| Pipeline layout | Validated mapping of descriptor ranges, root descriptors and push-constant ranges | Fail creation for layouts that cannot be represented; never silently drop bindings. |
| Graphics pipeline | Cached D3D11 shaders + input layout + rasterizer/blend/depth-stencil state | Validate topology, MRT count, formats, sample count and feature level. |
| Compute pipeline | CS shader and resource bindings | Expose only if the application actually requires compute and the selected feature level supports it. |
| Barriers / layouts | Hazard tracking and explicit unbind/rebind; D3D11 runtime performs implicit synchronization | Translate only meaningful hazards. Do not claim D3D12 resource-state semantics. |
| Queries / timestamps | D3D11 query objects with asynchronous result collection | Handle disjoint timestamp intervals and avoid blocking the render thread. |
| Ray tracing / AS / SBT | Unsupported on the D3D11 baseline | Capability false; calls fail explicitly. Do not create fake AS objects or silently no-op. |
| Capture | RenderDoc-compatible D3D11 capture integration where available | Return false when capture is unavailable. |

## Application usage found in video.cpp

The inspected renderer file contains:
- One call to `setGraphicsRootDescriptor`.
- One `createQueryPool`, one `resetQueryPool`, and two `writeTimestamp` call sites.
- No occurrences in this file of compute-pipeline creation, dispatch, raytracing-pipeline creation, acceleration-structure creation/build, SBT setup or ray dispatch.

This does not establish repository-wide non-use. The full application and shared libraries must be scanned before removing or declining any interface functionality.

## Shader and cache implications

The application currently includes DXIL shader headers under `UNLEASHED_RECOMP_D3D12` and SPIR-V headers unconditionally. Its CMake shader path must be inspected and changed separately to produce DXBC for D3D11. XenosRecomp currently has a DXIL generation option and links DXC; that is not a DXBC/Shader Model 5 pipeline.

The DXBC cache must be additive and versioned. Existing DXIL and SPIR-V entries must remain intact. Shader conversion must explicitly address unsupported SM6 constructs, Vulkan attributes, descriptor indexing and 64-bit GPU-address assumptions. A source-level HLSL rewrite alone is not evidence of SM5 compatibility: compile all generated variants with `D3DCompile` and validate reflection/binding layouts.

## Implementation order

1. Complete repository-wide RHI call-site and format/usage inventory.
2. Add D3D11-only Plume build option and source registration, with D3D12 Agility dependencies kept isolated.
3. Implement interface, device enumeration, feature-level negotiation, command queue, swap chain and a standalone clear/present/resize test.
4. Implement resources, views, framebuffers, descriptors, pipeline layouts and graphics PSO translation.
5. Implement query/timestamp behavior and the graphics root-descriptor compatibility path used by the renderer.
6. Add DXBC generation/cache and SM5 validation in XenosRecomp.
7. Integrate explicit backend selection and run the full application regression matrix.

## Acceptance gates

- D3D11-only CMake configure/build succeeds without D3D12 Agility SDK packages.
- Standalone test passes create-device, clear, present, resize, vsync and shutdown on a supported adapter.
- Every required interface method has a deliberate supported/unsupported behavior; no unimplemented pure virtual members or silent capability lies.
- Shader cache generation produces valid DXBC and validates all required entry points.
- Existing Vulkan and D3D12 configurations continue to build and retain behavior.
- Full game rendering, UI, video, MSAA/depth resolve, RenderDoc and device-loss behavior are validated on real Windows hardware.
- Performance claims are based on measured captures; Intel HD 4400 compatibility is not assumed from feature-level support alone.

## Additional shader-toolchain findings

Inspection of the current XenosRecomp implementation confirms:
- `DxcCompiler::compile` hard-codes `vs_6_0`, `ps_6_0` and `lib_6_3` targets.
- The generated cache currently stores DXIL and SPIR-V payloads; there is no DXBC payload or SM5 compilation path.
- The `compileLibrary` path is selected when the recompiler emits specialization constants. Shader Model 5 does not support DXIL-style library targets, so this cannot be handled by changing only the target profile string.
- `shader_cache.cpp` is generated by `XenosRecomp/main.cpp`; the cache entry schema and runtime decompression/loading code must be changed together if DXBC is added.

Consequently, DXBC work requires a distinct compilation branch using `D3DCompile` (or another compiler that genuinely emits DXBC), plus a design for shaders currently emitted as library objects. It also requires checking `shader_common.h` and generated source for unsupported SM6/Vulkan constructs before assuming the source is acceptable to the SM5 compiler. No DXBC support is implemented yet.

## Backend selection audit (current source)

The current `UnleashedRecomp/gpu/video.cpp` contains a three-value `GraphicsBackend` enum, but the operational selection path is still strictly two-backend:

- `CreateHostDevice` selects only Vulkan or D3D12 from `DetectWine()` and `Config::GraphicsAPI`.
- The retry path swaps only Vulkan and D3D12.
- The factory list contains only `CreateVulkanInterfaceWrapper` and `CreateD3D12Interface`.
- The successful-interface assignment maps the selected factory to Vulkan or D3D12; it has no D3D11 case.
- The D3D12 vendor redirection logic and crash-retry behavior are coupled to the current two-backend setup.
- The embedded shader macro currently chooses SPIR-V for Vulkan and DXIL for the non-Vulkan path. Adding D3D11 to the enum alone would therefore select DXIL for D3D11, which is invalid.

Consequently, D3D11 selection must not be enabled yet. Before wiring it into this function, the implementation needs:
1. A D3D11 factory and Plume backend that can create a real device.
2. A separate DXBC shader payload path; no D3D11 code may reuse the DXIL branch.
3. An explicit policy for `Auto`, forced D3D11, Wine, initialization failure and crash retry.
4. A three-way renderer label and configuration persistence path.
5. A deliberate policy for Intel hardware; the current D3D12-specific Intel redirection must not accidentally redirect D3D11 to Vulkan or misclassify the selected backend.

This is a source audit only. It does not establish that the enum migration or current D3D12/Vulkan behavior has been built or runtime-tested in this environment.
