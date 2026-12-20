---
name: qlua-testing
description: Design tests, mocks, and offline verification for QLua trading logic and QUIK transaction flows.
---

# QLua testing and harness design

Use when adding tests, diagnosing a strategy bug, building an emulator, or validating a change without a live QUIK terminal.

## Core design
Keep pure strategy logic independent from QUIK API calls where practical. Put terminal operations behind a small adapter with explicit inputs/outputs. Do not rewrite the whole project just to create a test seam.

A useful test harness has:
- A deterministic clock and deterministic market-data fixture.
- A fake terminal adapter for order submission, order/trade queries, and instrument metadata.
- An event queue that can deliver acknowledgements, fills, partial fills, cancellations, rejections, duplicate events, and out-of-order events.
- A transaction log containing intended request, returned result, and subsequent observed state.
- Assertions on both state changes and emitted transactions.
- Reproducible fixtures and a one-command test entry point where practical.

## Minimum scenarios
1. Valid order: expected transaction fields and state transition.
2. Invalid/missing quote, instrument metadata, account/client, or quantity: no unsafe order emitted.
3. Send failure and ambiguous outcome: no uncontrolled duplicate order.
4. Partial fill then cancel: filled quantity and remaining quantity reconcile correctly.
5. Cancel/fill race: terminal-observed final state wins; replacement logic is safe.
6. Rejection: state and logs explain failure; strategy does not loop indefinitely.
7. Duplicate and out-of-order callbacks: state remains consistent and idempotent.
8. Restart/reconnect: internal state is reconciled with open orders and positions.
9. Grid boundary: exact level, gap, and maximum-exposure limits are enforced.
10. Tick/lot rounding and price-limit boundaries.
11. Trading session closed, missing data, and instrument expiry/roll.
12. Stop requested while orders are active.

## Strategy/backtest quality
- Avoid look-ahead: a decision at time t may only use information available by t.
- Use bid/ask or a documented fill model, not automatically the candle close.
- Include fees, slippage, tick size, lot size, multiplier, margin, session rules, and expiry/roll where relevant.
- Distinguish signal quality from execution-model quality.
- Use in-sample data for development and untouched out-of-sample data for evaluation; prefer walk-forward checks.
- Report drawdown, exposure, turnover, rejected/unfilled orders, tail scenarios, and sensitivity to costs—not just net profit or win rate.
- Parameter sweeps are not evidence by themselves; explain search space and overfitting risk.
- Never describe a strategy as profitable based only on a toy mock or a single favorable period.

## If there is no test runner
Start with the smallest practical harness using the Lua interpreter available to the project. If QLua-specific behavior cannot run outside QUIK, mock only the boundary and label those tests as unit/integration approximations. Keep a short list of manual smoke tests to run in a demo terminal.
