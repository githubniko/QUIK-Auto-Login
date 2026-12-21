---
name: qlua-strategy-analysis
description: Analyze and validate QUIK trading-strategy logic, grid systems, execution assumptions, risk limits, and backtest methodology.
---

# QLua strategy analysis

Use for strategy changes, parameter selection, risk analysis, backtests, and diagnosing unexpected exposure or P&L.

## Analysis before coding
1. Translate the request into measurable rules: entry, add-on, exit, maximum exposure, trading hours, and stop conditions.
2. List state variables and invariants. For grid strategies, track each level/order/fill explicitly if levels can have different lot sizes or steps.
3. Define risk constraints independently of profit targets: maximum lots/notional, margin buffer, maximum open orders, maximum adverse move, daily loss stop, and behavior after data/API failure.
4. Separate strategy logic, execution model, and risk controls. Do not silently alter one while tuning another.
5. Ask for missing contract metadata or execution assumptions only when necessary; otherwise mark assumptions explicitly.

## Grid-specific checks
- A net position does not uniquely identify which levels filled when grid spacing/lots vary, fills are partial, or manual orders exist.
- Define whether the grid is anchored to a fixed price, rolling reference, VWAP, or last fill; define reset/recenter conditions.
- Analyze one-way trends, gaps, volatility expansion, limit moves, session breaks, and illiquid books.
- Calculate worst-case lots, margin usage, and mark-to-market loss across each adverse level. Include contract multiplier and currency.
- Verify that take-profit orders do not over-close or reverse the position after partial fills.
- Define how manual trades and external orders are treated.
- Stress test cancellation delays, missing quotes, rejected orders, restart, and loss of connectivity.
- Nonuniform grid and dynamic lot sizing require per-level execution records; don't reconstruct them from current net position alone.

## Evidence standards
- State data source, time range, instrument, contract/roll method, fees, slippage, and fill assumptions.
- Separate observed results from simulated assumptions and hypotheses.
- Include baseline comparison, out-of-sample period, parameter sensitivity, drawdown, time under water, exposure, margin peaks, and tail scenarios.
- Avoid selecting parameters solely because they maximize historical return. Prefer robust plateaus over sharp optima.
- If QUIK cannot provide historical data for sweeps, identify the missing data dependency and design a CSV/import-based offline harness rather than pretending terminal-only testing is enough.
- Do not promise monthly returns or imply that backtests guarantee future performance.
