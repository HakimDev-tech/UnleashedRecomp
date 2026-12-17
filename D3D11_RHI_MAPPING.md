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

## Renderer call-site inventory (expanded)

A direct source scan of the current GPU renderer files found the following Plume calls in `UnleashedRecomp/gpu/video.cpp` (counts are syntactic call-site counts, not runtime frequency):

| API | Call sites |
|---|---:|
| `createBuffer` | 9 |
| `createTexture` | 8 |
| `createShader` | 5 |
| `createGraphicsPipeline` | 22 |
| `createFramebuffer` | 4 |
| `createCommandQueue` | 2 |
| `createCommandFence` | 2 |
| `createCommandSemaphore` | 2 |
| `createQueryPool` | 1 |
| `createSampler` | 2 |
| `setGraphicsDescriptorSet` | 7 |
| `setGraphicsRootDescriptor` | 1 |
| `drawInstanced` | 4 |
| `drawIndexedInstanced` | 4 |
| `resetQueryPool` | 1 |
| `writeTimestamp` | 2 |
| `resolveTexture` | 1 |
| `resolveTextureRegion` | 1 |

The inspected GPU UI helper and video patch translation units had no direct occurrences of the searched device/command API methods. This is a targeted scan of renderer-facing files, not a full transitive repository scan; call sites through helper wrappers or other translation units may still exist.

### Important D3D11-specific findings

- The renderer creates both a primary queue and a `RenderCommandListType::COPY` queue. D3D11 has no independent copy queue. The D3D11 implementation must serialize copy work on the immediate context or use deferred contexts only where the semantics and resource lifetime are safe. It must not claim asynchronous queue overlap.
- The renderer uses fences and semaphores around frame submission and swap-chain acquisition/presentation. D3D11 needs an explicit event-query/fence emulation with well-defined CPU waits and ordering; semaphores cannot be treated as native D3D12 fence objects.
- The single `setGraphicsRootDescriptor` call site is in `SetRootDescriptor`. The non-Vulkan path passes a buffer reference and index; Vulkan instead writes a 64-bit device address through push constants. D3D11 has no GPU virtual-address root descriptor. This call must be traced to its shader-side meaning and represented as an explicit bounded SRV/CBV binding (or a redesigned shader binding) before D3D11 can run the guest shaders. Returning a fake device address is not acceptable.
- Timestamp query writes bracket the renderer command stream. D3D11 timestamp support requires a `TIMESTAMP_DISJOINT` interval and non-blocking result collection; the existing two-query interface usage must be mapped without stalling every frame.
- The application uses descriptor sets at graphics set indices 0 through 3. D3D11 must translate the actual descriptor range declarations into stage-specific SRV/UAV/CBV/sampler slots and apply them before draw calls. Descriptor set index itself is not a native D3D11 concept.

## Proposed D3D11 object model

The implementation should use WRL `Microsoft::WRL::ComPtr` for COM ownership and keep public Plume interfaces as thin adapters:

- `D3D11Interface`: DXGI adapter enumeration and device creation entry point.
- `D3D11Device`: device/context, feature level, adapter description, capabilities, format/sample queries and object factories.
- `D3D11CommandQueue`: immediate-context submission serialization, event-query fence waits and swap-chain creation.
- `D3D11CommandList`: deferred-context recording where supported, otherwise a carefully serialized immediate-context command recorder; explicit state cache and hazard unbinding.
- `D3D11SwapChain`: DXGI swap chain and back-buffer texture wrappers, resize/present/occlusion handling.
- `D3D11Buffer` / `D3D11Texture` and view wrappers: validated descriptors, map/unmap and COM lifetime.
- `D3D11DescriptorSet`: CPU-side typed binding table; bind to shader stages at pipeline/descriptor application time.
- `D3D11PipelineLayout`: validated mapping from Plume descriptor ranges to fixed D3D11 register slots and constant-buffer ranges.
- `D3D11GraphicsPipeline`: compiled VS/PS plus input layout and immutable rasterizer/blend/depth state objects.
- `D3D11Framebuffer`: RTV/DSV collection with dimension/sample compatibility validation.
- `D3D11QueryPool`: timestamp/disjoint query objects and asynchronous result storage.
- `D3D11CommandFence` / `D3D11CommandSemaphore`: explicit query-backed synchronization wrappers with documented CPU/GPU semantics.

Do not start by copying the D3D12 descriptor heap allocator or D3D12 resource-state tracker. Those mechanisms are backend-specific and would encode the wrong synchronization model for D3D11.

### Root constant-buffer binding semantics

The source-level trace resolves the one graphics root-descriptor call site more precisely:

- The non-Vulkan pipeline layout declares root descriptors 0, 1 and 2 as `CONSTANT_BUFFER`.
- Root descriptor 0 receives the vertex constant upload allocation.
- Root descriptor 1 receives the pixel constant upload allocation.
- Root descriptor 2 receives shared constants; the gamma-correction pass also uses root descriptor 2 for its small constants.
- The Vulkan path instead passes the corresponding 64-bit device address through push constants.

This is not a general arbitrary GPU-address feature in the current renderer path: it is a dynamic constant-buffer binding contract. A D3D11 implementation can represent it using dynamic constant buffers and `VSSetConstantBuffers` / `PSSetConstantBuffers` (plus other stage bindings only if shader reflection proves they are needed), provided it correctly handles allocation offsets and D3D11 constant-buffer offset alignment/range limits. D3D11.1 constant-buffer range binding may be used when available; the baseline path must otherwise use per-allocation buffer objects or a safe update strategy. The implementation must not pass a raw fake device address to HLSL.

The upload allocator currently creates a large mapped upload buffer and suballocates aligned ranges. Its current `0x100` alignment is stricter than the classic D3D11 constant-buffer 16-byte requirement, but D3D11.0 cannot bind an arbitrary subrange of a constant buffer. The backend therefore needs an explicit strategy for suballocated CBVs (D3D11.1 range binding with capability checks, or dedicated/rotated constant-buffer objects) and must preserve in-flight data until the GPU has consumed it.

## Descriptor and pipeline-layout contract

Inspection of `plume_render_interface_builders.h` confirms that descriptor sets are built from typed, potentially sparse register ranges. The set's public descriptor indices are contiguous logical indices in insertion order, while each range also carries a shader register and descriptor type. A D3D11 backend must preserve this distinction:

- Keep a CPU-side descriptor array indexed by the Plume logical descriptor index.
- Keep the shader register, range count and descriptor type from each layout range.
- Apply resources to the correct D3D11 stage and register slots when the set is bound.
- Validate collisions and register limits at pipeline-layout creation time.
- Reject acceleration-structure descriptors and unsupported unbounded/bindless ranges.
- Track resource aliasing so a resource is not simultaneously left bound for conflicting input/output roles.

The pipeline-layout builder labels root descriptors as D3D12-only. D3D11 should not reinterpret all root descriptors generically; for the currently traced three constant-buffer roots, it may map the known constant-buffer contract to D3D11 CBV slots. Any other root descriptor type or layout must fail validation unless a separate, explicitly designed mapping is implemented.

## Initial D3D11 capability policy

The capability structure must describe actual D3D11 behavior, not the feature set of the GPU in isolation. Initial conservative values for a baseline D3D11 implementation:

| Capability | Initial policy | Reason |
|---|---|---|
| `raytracing`, `raytracingStateUpdate` | false | No D3D11 raytracing API. |
| `descriptorIndexing` | false | No D3D12/Vulkan-style descriptor indexing contract. |
| `bufferDeviceAddress` | false | No general GPU virtual address exposure. |
| `sampleLocations` | false | No portable D3D11 equivalent to programmable sample positions. |
| `resolveRegion`, `resolveModes` | false initially | D3D11 resolve semantics are more limited; enable only after a precise implementation and tests. |
| `dynamicDepthBias` | false initially | D3D11 rasterizer depth-bias values are immutable state; changing them requires state recreation/cache lookup. |
| `triangleFan` | false | D3D11 primitive topology does not provide native triangle-fan topology. |
| `gpuUploadHeap` | false | No direct equivalent to D3D12 GPU upload heaps. |
| `queryPools` | true only after implementation | Timestamp/occlusion query support must be validated and asynchronously collected. |
| `geometryShader` | feature-level dependent | Set from the negotiated feature level, not assumed. |
| `packed16BitFormats` | per-format support query | Validate required DXGI formats and bind usages. |

This table is an implementation policy, not a claim that these capability values have already been wired into code. The renderer's configuration and pipeline creation paths must be checked against every disabled capability before D3D11 can be selected.

## Next implementation gate

Before writing the first backend class, the remaining design blocker is the complete descriptor-layout and pipeline-state usage inventory, including the exact register ranges and shader stage visibility generated for the game shader corpus. This is necessary to avoid choosing a D3D11 register allocation that later conflicts with generated HLSL/DXBC.

## Shader format contract update

Plume's shared `RenderShaderFormat` enum now includes `DXBC` as a distinct format (commit `aec1ef70eb8539553c226bdf6814190949c5f321` in `HakimDev-tech/plume`). The D3D11 path must advertise `DXBC` and reject DXIL/SPIR-V blobs; the D3D12 path continues to advertise and accept only `DXIL`. This enum addition does not itself implement DXBC compilation, shader cache storage, or shader creation.

## D3D11 event-query synchronization primitive

Plume now contains `D3D11EventSync` (`plume_d3d11_sync.h/.cpp`, commits `906a89b` and `ce5303b` in `HakimDev-tech/plume`). It wraps a `D3D11_QUERY_EVENT` and exposes signal, non-blocking poll, and CPU wait operations. A query cannot be re-signaled until the previous signal has completed. The wait path flushes the immediate context, polls with `D3D11_ASYNC_GETDATA_DONOTFLUSH`, and yields/sleeps while pending.

This is deliberately a CPU synchronization primitive over one immediate context. It is not a native GPU semaphore, does not create asynchronous copy/compute queues, and must not be used concurrently against the same immediate context from multiple threads without external serialization. The class implements the Plume fence/semaphore marker interfaces, but queue submission and ownership integration remain unimplemented.

The native swapchain cleanup now also resets its cached back-buffer index when releasing buffers (commit `be0039c` in `HakimDev-tech/plume`). This is a lifecycle correction, not a complete resize/present validation.
