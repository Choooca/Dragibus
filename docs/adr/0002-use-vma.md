# 0002. Use VMA for GPU memory allocation

- **Status:** Accepted
- **Date:** 2026-12-04

## Context

GPU memory is currently allocated by hand in `src/render/rhi/vulkan/resource_utils.cpp`, with one allocation per resource. Writing a sub-allocator by hand (memory types, alignment, heaps, defragmentation) is a large task, and the engine targets both Vulkan and D3D12.

## Decision

We will use the Vulkan Memory Allocator (VMA) for Vulkan buffers and images, replacing the hand-written allocation.

## Consequences

- Sub-allocation, memory type selection and alignment are handled by a battle-tested library.
- D3D12 Memory Allocator (D3D12MA) follows the same model, so the RHI's buffer/image creation can stay aligned across both backends.
- A new dependency to add through vcpkg.
- Less hands-on exposure to raw memory management; VMA's documentation is the place to learn what it does underneath.
