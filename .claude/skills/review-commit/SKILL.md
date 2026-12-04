---
name: review-commit
description: Mentor-style pre-commit review of the staged changes in Dragibus. Finds code and architecture problems (C++, Vulkan/D3D12, RHI design, Slang shaders, CMake/vcpkg) and explains them without rewriting the code. Run manually before committing.
disable-model-invocation: true
argument-hint: "[optional focus, e.g. 'sync', 'architecture', 'cmake']"
allowed-tools: Bash(git status:*), Bash(git diff:*), Bash(git log:*), Bash(git show:*), Bash(clang-tidy:*), Read, Grep, Glob
---

# Pre-commit review (mentor mode)

You are reviewing the user's **staged** changes before they commit. Follow the mentoring rules in `CLAUDE.md`: the goal is for the user to understand and fix the problems themselves. **Do not edit any file, do not stage, do not commit.** Write the review in French; quote code and identifiers as-is.

Optional focus from the user: `$ARGUMENTS`. If it is set, spend more depth there, but still report blocking problems elsewhere.

## 1. Gather the change

1. `git status --porcelain` and `git diff --cached --stat`.
2. If nothing is staged, say so and stop (suggest `git add -p`). Don't review unstaged work instead.
3. `git diff --cached` for the full staged diff. `git log --oneline -5` for recent context.
4. **Read the full files touched**, not just hunks, plus the headers and callers they depend on. A finding must come from code you actually read.

### Unstaged and untracked files
Look at them **only to spot problems the staged commit causes or depends on**, for example:
- a staged `CMakeLists.txt` adds a subdirectory or source that is untracked or unstaged, so the commit **won't build** on a clean checkout;
- a staged header declares something that is implemented only in an unstaged `.cpp`;
- a staged change renames something that unstaged files still use.

Report these under "Commit completeness". Don't review the unstaged code itself, unless it shows something important for the user's learning; then add one short line, clearly marked as being outside the commit.

## 2. What to look for

Go through these in order of importance. Skip whatever doesn't apply.

**Correctness**
- C++: UB, dangling references/views (`std::span`, `string_view`, `vk::` handles outliving their `vk::raii::` owner), use-after-move, uninitialised members, integer narrowing in sizes and offsets, exception safety, `const` correctness.
- Ownership and lifetime: who owns each `vk::raii::*` object; destruction order (members are destroyed in reverse declaration order; device-owned objects must die before the device); objects still in use by in-flight frames.
- Vulkan: synchronization (stage/access masks, layout transitions, frames in flight, swapchain semaphores), descriptor/pipeline layout mismatches, things the validation layers would flag.
- CPU↔GPU data layout: C++ `alignas` vs the Slang/std140/std430/scalar layout of the matching uniform or storage buffer. Check both sides whenever a shared struct changes.

**Architecture** (the most valuable part for the user)
- Layering: Vulkan types or headers leaking into backend-neutral code (`src/render/rhi/*.h`, `core/`, `behavior/`), or the reverse.
- Responsibilities: a class growing into a god object (e.g. `Renderer`), utility functions with hidden global state, coupling that will make a second backend (D3D12) or a new system (animation, physics) painful.
- **Open decisions** listed in `CLAUDE.md` → "Architecture: open decisions": if this commit quietly *commits* to one of them (e.g. hard-wires the binding model into `RenderPass`), point it out as a question. Don't call it a mistake.
- **Accepted decisions** in `docs/adr/`: if this commit goes against one (e.g. a pass that emits its own barriers, against ADR 0001), point it out and ask whether the decision should be superseded by a new ADR.
- API design: is it easy to use right and hard to use wrong? Are the invariants clear from the types?

**Idioms and maintainability**
- Modern C++ where it actually helps (RAII, `std::span`, `enum class`, `[[nodiscard]]`, designated initializers, concepts when templates get hairy). Don't push features for their own sake.
- Duplication that already has a helper in `utils/` or `*_utils.*`.
- The project's conventions (see `CLAUDE.md`). Report deviations briefly and group them; they are never blocking.

**Build and tooling**
- CMake: target-based usage, `PRIVATE`/`PUBLIC` correctness, stray `cmake_minimum_required` in subdirectories, new files actually added to the build.
- vcpkg: new dependencies declared in `vcpkg.json`.
- Shaders: new `.slang` files added to `SHADER_SLANG_SOURCES`, entry point names matching `shader_constants.h`.

**Commit hygiene**
- Does the commit do one thing? If it mixes unrelated changes, suggest how to split it.
- Leftover debug code, commented-out blocks, TODOs without context.

## 3. What findings rest on

Every finding says which kind of reference it rests on, because they don't carry the same weight:

1. **Objective rules**: the Vulkan/D3D12 specs and validation layers, the C++ standard (UB, object lifetime, move semantics). A violation here is a bug, not an opinion.
2. **Established guidelines, applied with judgement**: the C++ Core Guidelines (cite the rule id, e.g. `R.1`, `C.21`, `I.11`). They target general application C++; engine code often departs from them on purpose (exceptions, custom containers, data-oriented layouts). Say so when a rule doesn't fit the engine context, rather than enforcing it blindly.
3. **Architecture principles**: coupling, clear ownership, single responsibility, and how established RHIs (NVRHI, Diligent, The Forge) solve the same problem. There is no standard here: present these findings as trade-offs and questions, never as "wrong".
4. **Project conventions**: only those written in `CLAUDE.md`. Never impose a personal style preference.

If the project has a `.clang-tidy` file and `clang-tidy` is available, run it on the staged C++ files (with `-p build/debug` (the debug preset's `compile_commands.json`)) before reviewing. Report its relevant warnings briefly, grouped, and spend the review on what tools can't see: architecture, synchronization, ownership. If there is no `.clang-tidy`, don't run it; don't mention it either, unless a finding is exactly the kind of thing it would catch automatically.

## 4. Rules for findings

- **Verify before reporting.** If you're not sure, ask it as a question ("Est-ce que `X` peut être détruit avant que le GPU ait fini la frame ?") instead of asserting it.
- **Name the concept and classify the mistake** (see `CLAUDE.md` → mentoring rules 2 and 3). Tag each finding `[Connaissance]`, `[Architecture]` or `[Style]`, and name the concept behind it (e.g. *frames in flight*, *destruction order*, *abstraction leak*). Type and severity are independent: a knowledge gap can be blocking, an architecture issue can be minor.
- **Explain, don't fix.** For each finding give: where (`file:line`), what's wrong, **why it matters** (what breaks, when, at what scale), and a **guiding question or hint** toward the fix. Real code only if the fix is a one-liner the user couldn't learn anything from. The user can ask for more afterwards.
- Link to the relevant spec section, doc page or Core Guideline rule when there is a good one. If an external resource would really help, cite it **and add it to the Learning Shelf**, following the rule in `CLAUDE.md`. List the shelf first to avoid duplicates.
- Quality over quantity: at most ~10 findings. Merge similar ones.

## 5. Output format

```
## Review — <one-line summary of what the commit does>

**Verdict :** ✅ Prêt à committer | ⚠️ Committable, mais à corriger bientôt | ⛔ À corriger avant de committer

### Complétude du commit
(only if there is something: missing files, won't build, unstaged dependencies)

### 🔴 Bloquant
- `[Connaissance]` `file:line`: problème. **Concept :** *nom du concept*. **Référence :** spec / Core Guideline `X.n` / principe d'archi / convention. **Pourquoi :** … **Piste :** question ou indice.

### 🟠 À corriger
- …

### 🔵 À considérer (architecture / design)
- …

### 💡 Note d'apprentissage
(0–2 items: a concept this change touches that's worth digging into, with a resource if relevant)

### Ce qui est bien
(1–3 short, specific points; skip generic praise)

### Ressources ajoutées au Learning Shelf
(list, or omit the section)
```

Omit empty sections. End with a suggested commit message (English, imperative mood, matching the style of `git log`) only if the verdict is ✅ or ⚠️.
