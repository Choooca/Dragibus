# Architecture Decision Records

One file per architecture decision, in the format described by Michael Nygard ([Documenting Architecture Decisions](https://cognitect.com/blog/2011/11/15/documenting-architecture-decisions)).

- Files are numbered and never renumbered: `NNNN-short-title.md`.
- An ADR is not edited once accepted. If a decision changes, write a new ADR and mark the old one `Superseded by NNNN`.
- Start a new one from [`template.md`](template.md).

| # | Decision | Status |
|---|----------|--------|
| [0001](0001-defer-render-graph.md) | Defer the render graph until after the RHI | Accepted |
| [0002](0002-use-vma.md) | Use VMA for GPU memory allocation | Accepted |
