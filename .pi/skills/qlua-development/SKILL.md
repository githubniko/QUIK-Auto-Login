---
name: qlua-development
description: Implement and modify Lua scripts for the QUIK terminal using QLua APIs, with compatibility checks and safe order/event handling.
---

# QLua development

Use this skill for new QLua code, bug fixes, refactoring, and QUIK API integration.

## QLua documentation

- The local QLua documentation is located outside this repository, one level up: `..\_QLUA\docs\`.
- Consult it before using any QLua/QUIK API. Do not invent function signatures, callback names, or field names; verify them against the local docs and existing project code.

## Procedure
1. Inspect the repository and locate the script entry point, callback registration, transaction builders, API wrappers, logging, and shutdown path.
2. Identify runtime compatibility and QUIK API assumptions. Search local docs and existing code before using an API. Never invent a function signature.
3. Write a short behavior contract: inputs, outputs, state changes, errors, and invariants.
4. Keep strategy calculations separate from terminal I/O where practical. Use existing wrappers rather than duplicating API details.
5. Implement the smallest safe change. Use `local` by default; expose only QLua-required callbacks and intentional public functions.
6. Check all external inputs: `nil`, empty strings, unexpected types, invalid prices/quantities, missing quotes, stale IDs, and API errors.
7. Check lifecycle behavior: initialization, repeated callbacks, stop/restart, reconnect, and cleanup.
8. Add or update deterministic tests/mocks for pure logic and transaction generation.
9. Review the final diff for compatibility, duplicate sends, unsafe assumptions, and unrelated edits.
10. Report what was tested outside QUIK and what still needs a terminal smoke test.

## QLua specifics
- QLua is not interchangeable with arbitrary modern Lua. Match syntax and standard-library usage to the target terminal's embedded runtime.
- Confirm callback names and signatures from project documentation or the target QUIK documentation. Do not guess.
- Confirm the exact field names and accepted value formats for transaction tables and order/trade records.
- Normalize prices to instrument tick size and quantities to lot size using instrument metadata; do not rely on decimal formatting alone.
- Keep API calls and callback handlers defensive. Log enough identifiers to reconstruct an order lifecycle without logging secrets.
- Do not block callbacks with long calculations, file scans, network I/O, or busy-wait loops.
- Make stop behavior explicit: stop creating new orders, finish or cancel only according to the configured policy, and release resources.

## Method documentation

- Every function/method must have a LuaDoc-style comment directly above it.
- The comment must explain what the function does and document every parameter and return value.
- Required format:
  ```lua
  --- Brief description of what the function does.
  --- @param name type description
  --- @return type name description
  local function example(name)
  ```
- Use `---` lines for all descriptions and tags.
- Document all parameters with `@param name type description`.
- Document all return values with `@return type name description`, including `nil`.
- For functions without a return value, document it as `--- @return nil`.
- Keep comments focused on the contract: what the function does, its inputs, outputs, and side effects.

## Acceptance checklist
- [ ] Target Lua/QLua compatibility checked.
- [ ] API signatures/fields verified against `..\_QLUA\docs\` or existing wrappers.
- [ ] Every function/method has a LuaDoc block with a description and all `@param` / `@return` entries.
- [ ] No accidental global variables.
- [ ] External values and API return values validated.
- [ ] Order states and partial fills handled where relevant.
- [ ] Duplicate-event/retry behavior considered.
- [ ] Tests or a precise reason why tests cannot run.
- [ ] Diff is focused and no unsupported test claims are made.
