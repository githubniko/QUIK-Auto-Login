---
name: ponytail-qlua
description: Apply Ponytail-inspired minimalism to QLua changes without sacrificing trading safety, compatibility, validation, or tests.
---

# Ponytail for QLua

The objective is the smallest correct change, not the fewest lines at any cost.

Before implementing, climb this ladder and stop at the first adequate rung:
1. Is the requested behavior necessary? Clarify the actual problem; avoid speculative features.
2. Does the current code already provide it? Reuse existing helpers and patterns.
3. Can a standard Lua feature solve it on the target runtime?
4. Can the existing QUIK/QLua API solve it directly?
5. Is there already a project dependency or adapter for it?
6. Can a small local change solve it?
7. Only then introduce a new helper or abstraction.

Rules:
- Read surrounding code before writing.
- Prefer a focused diff over broad cleanup.
- Do not create a framework for one call site.
- Do not add configuration options until there are at least two concrete use cases or a clear operational need.
- Do not add defensive code for impossible states without evidence; do validate external/API boundaries.
- Do not collapse order lifecycle logic into a terse one-liner if it becomes harder to audit.
- Do not remove tests, logs, reconciliation, limits, or error handling to reduce code.
- For money, order state, prices, quantities, persistence, and security-sensitive inputs, include a focused test when feasible.
- Any intentionally deferred improvement must be recorded with why it is safe to defer and what would trigger revisiting it.
- After implementation, ask: can any new code be deleted while preserving correctness? Can an existing helper replace it?
- Review the diff for unrelated formatting, renaming, or architecture changes.
