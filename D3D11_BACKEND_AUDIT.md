# D3D11 Backend — Initial Integration Audit

Date: 2026-12-17

## Scope

This audit records the repository and API facts verified before implementing the D3D11 backend. It is not a claim of runtime support.

## Repository integration

- Parent repository: `HakimDev-tech/UnleashedRecomp`.
- Plume submodule path: `thirdparty/plume`; upstream is `renderbag/plume`; fork is `HakimDev-tech/plume`.
- XenosRecomp submodule path: `tools/XenosRecomp`; upstream is `hedge-dev/XenosRecomp`; fork is `HakimDev-tech/XenosRecomp`.
- Parent `.gitmodules` now points those two submodules at the user's forks.
- The parent tree's current gitlink commits were checked against the fork commit endpoints and exist in both forks. The gitlink hashes therefore do not need to change merely to switch the submodule remotes.
- There is a separate `tools/XenonRecomp` submodule entry; it is unrelated to XenosRecomp and must not be renamed or changed as part of this backend work.

## Plume RHI contract

The public interface is defined in `plume_render_interface.h` and `plume_render_interface_types.h`, not in a generic `plume.h`.

The abstract contract includes:
- `RenderInterface` and `RenderDevice`.
- Command queues, command lists, swapchains, fences and semaphores.
- Buffers, textures, texture/buffer views, pools and framebuffers.
- Shaders, samplers, graphics/compute/raytracing pipelines and pipeline layouts.
- Descriptor sets, push constants and root buffer descriptors.
- Query pools, barriers, copy/resolve operations and capture hooks.
- Acceleration-structure and raytracing methods in the common interface.

The D3D12 backend has concrete classes for these objects in `plume_d3d12.h/.cpp`. This implementation is a useful reference for ownership, resource mapping, descriptor handling and swapchain behavior, but D3D11 cannot reuse D3D12 root signatures, descriptor heaps, resource barriers or command-list assumptions directly.

The common virtual interface contains methods that D3D11 cannot implement natively (notably raytracing/acceleration structures and D3D12-only discard behavior). The D3D11 backend must define explicit unsupported-capability behavior and safe method failure/no-op semantics where the application never calls those methods. It must not advertise unsupported features.

## Plume build integration

Current `plume/CMakeLists.txt`:
- Always compiles `plume_vulkan.cpp`.
- On Windows, adds `plume_d3d12.cpp`, `plume_d3d12.h` and D3D12MA.
- Has no D3D11 source, option or D3D11/DXGI link configuration.

A D3D11 implementation belongs in the Windows-specific source list. It will require Windows SDK headers and explicit D3D11/DXGI link dependencies. Avoid pulling in D3D12 Agility SDK dependencies for the D3D11-only configuration.

## Application integration

- Renderer selection and most backend-specific branches live in `UnleashedRecomp/gpu/video.cpp`.
- The current D3D12 option is `UNLEASHED_RECOMP_D3D12`, default ON on Windows. A separate D3D11 option and an unambiguous graphics API configuration are required; merely adding D3D11 to the enum is not sufficient.
- The app creates a Plume interface, device, queues, swapchain, pipelines and resources. It uses root buffer descriptors and backend-dependent shader cache selection.
- The inspected `video.cpp` contains no direct calls to compute pipeline creation, dispatch, raytracing pipeline creation, acceleration-structure creation or ray dispatch. This must be rechecked across the full repository before deciding which common RHI methods can safely report unsupported.
- Current D3D12/Vulkan retry and vendor-redirection behavior must be preserved; a third backend needs a deliberate selection and crash-retry policy.

## Shader build integration

- `UnleashedRecomp/CMakeLists.txt` compiles the application's embedded shaders with DXC as Shader Model 6.0 (`vs_6_0` / `ps_6_0`) for DXIL and SPIR-V.
- `UnleashedRecompLib/CMakeLists.txt` runs XenosRecomp to generate `shader/shader_cache.cpp`.
- `tools/XenosRecomp/XenosRecomp/CMakeLists.txt` currently builds XenosRecomp against DXC and optionally emits DXIL. It has no DXBC/SM5 generation path.
- D3D11 requires an explicit SM5-compatible shader path and DXBC cache. DXIL cannot be passed to D3D11. SPIR-V is not a substitute for DXBC.
- D3D12-style bindless descriptor assumptions and modern HLSL constructs must be audited and transformed into bounded D3D11 register bindings before claiming shader compatibility.

## Immediate engineering decisions

1. Keep existing D3D12 and Vulkan as the default/known-good paths.
2. Add D3D11 as an opt-in Windows backend only after CMake, configuration and fallback logic are designed together.
3. Implement the D3D11 RHI in Plume first, with a minimal test application for device creation, clear, present, resize and resource lifetime.
4. Add SM5/DXBC generation as a separate shader-cache variant; do not replace DXIL/SPIR-V.
5. Do not add empty stubs that make the application appear to support D3D11 before the required interfaces are implemented.

## Remaining audit items

- Full repository scan for all common RHI methods and resource types used outside `video.cpp`.
- Detailed format/feature matrix for Xbox 360 guest formats versus DXGI/D3D11 support.
- Constant-buffer packing and register assignment design for SM5.
- Swapchain/window integration details and device-loss recovery.
- Windows build and runtime validation on an actual D3D11 device.
- Intel HD 4400 feature-level/driver support and performance measurements.
