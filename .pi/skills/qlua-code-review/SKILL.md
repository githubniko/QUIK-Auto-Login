---
name: qlua-code-review
description: Review QLua/QUIK code and diffs for runtime compatibility, order lifecycle defects, exposure risks, and actionable correctness issues.
---

# QLua code review

Review the code as a correctness and operational-safety exercise, not as a style contest.

## Review process
1. Read the diff, then trace affected functions and state through all callers and callbacks.
2. Establish target runtime/API version. Mark unverified API assumptions as questions, not confirmed defects.
3. Trace the full lifecycle: intent → transaction creation → submission → acknowledgement → active/partial/fill/cancel/reject → reconciliation → restart.
4. Test mentally or with fixtures for duplicate callbacks, out-of-order events, partial fills, nil/malformed fields, reconnect, and API ambiguity.
5. Check arithmetic against tick size, lot size, contract multiplier, currency, commissions, and sign conventions.
6. Check resource lifecycle, logging, stop/restart behavior, and whether failures can leave stale state.
7. Prefer a few high-confidence findings over a long list of speculative suggestions.

## High-value checks
- A send call is treated as success without checking documented results or later events.
- A failed/ambiguous submission is retried and can create a duplicate live order.
- Position is used as a proxy for per-order or per-grid-level execution despite partial fills or nonuniform levels.
- Cancellation is assumed complete before a replacement order is sent.
- State updates happen only on one callback path and miss rejection/cancel/partial-fill cases.
- Startup initializes internal state without reconciling terminal-observed orders/positions.
- Price/quantity rounding can violate tick/lot rules.
- Wrong class code, security code, account/client, operation side, or transaction field.
- Missing quote or stale data silently becomes zero or a plausible price.
- Unbounded loops, repeated sends, callback blocking, or retry storms.
- Stop/restart can leave active orders or permit old callbacks to mutate new state.
- Backtest logic assumes fills at prices that were not realistically executable.

## Findings format
For each finding:
- `[Critical|High|Medium|Low]` title
- File and line(s)
- Concrete scenario that triggers it
- Consequence
- Smallest recommended fix
- Confidence: verified / likely / needs API-version confirmation

Do not mark formatting, naming, or speculative race conditions as defects unless you can show impact. If no findings: state what was inspected, what tests were run, and limitations.
