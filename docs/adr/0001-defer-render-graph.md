# 0001. Defer the render graph until after the RHI

- **Status:** Accepted
- **Date:** 2026-12-04

## Context

The Vulkan renderer records its whole frame in `Renderer::RecordCommandBuffer`: a geometry pass into an HDR offscreen target, then a tonemap pass into the swapchain image, with image layout transitions written by hand between them. A `RenderPass` abstraction is being introduced in `src/render/rhi/vulkan/RenderPass/`.

A render graph (passes declare the resources they read and write; the graph derives barriers, ordering and transient resource lifetimes) was considered. Two forces argue against it now:

- A render graph manipulates resources, resource states and barriers, which is exactly what the RHI must abstract. The RHI (Vulkan + D3D12) doesn't exist yet, so a graph written now would be `Vulkan::`-specific and rewritten later.
- With 2–3 passes in a fixed order, hand-written barriers are manageable; the problems a graph solves aren't felt yet.

## Decision

We will not build a render graph before the RHI. Meanwhile:

- Passes derive from a `RenderPass` base class and implement `Record(command_buffer, frame_context)`.
- Per-frame resources (image views, extent, per-frame descriptor sets) reach passes through a `FrameContext` struct passed to `Record`; formats are given at construction, when pipelines are created.
- **Barriers stay out of the passes.** They are written by hand in the `Renderer` code that sequences the passes.

## Consequences

- Passes only depend on what they receive in `Record`, so a future graph can replace the `Renderer`'s sequencing code without touching them.
- Pass order and barriers are manual: adding or reordering a pass means updating transitions by hand. Synchronization validation should be enabled to catch mistakes.
- `FrameContext` may grow into a catch-all as passes are added; that growth is the signal to revisit (blackboard, render graph).
- The shadow pass is the next test of this split.
