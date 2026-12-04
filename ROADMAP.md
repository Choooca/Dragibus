# Dragibus roadmap

Living list of milestones. Reorder and check items freely; architecture decisions live in `CLAUDE.md`, not here.

## Now

- [ ] Pass base class in `src/render/rhi/vulkan/RenderPass/` (barriers stay in the `Renderer`)
- [ ] Move geometry and tonemap passes onto it
- [ ] Shadow pass (depth-only attachment, sampled by the lighting pass)

## Next

- [ ] Implement VMA
- [ ] RHI abstraction (Vulkan + D3D12)

## Later

- [ ] Render graph (on top of the RHI)
- [ ] ...

## Done

- [x] PBR + lighting module
- [x] clang-tidy + CMake presets
