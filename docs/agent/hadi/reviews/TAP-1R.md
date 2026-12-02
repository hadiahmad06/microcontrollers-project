<!-- [AI-GENERATED: Claude Code] -->
# TAP-1R: review of the software double-tap detector

Reviewer: review-mpu (wrote none of the code). Working for: hadi.
Scope: `firmware/src/tap.c`, `firmware/src/tap.h` from `git diff 4f229c9^ 4f229c9 -- firmware/`.
Reviewed against `docs/agent/hadi/briefs/MPU_spec.md` section 5, AGENTS.md section 7, CONTRACTS C5 Events.
Nothing was changed; only this file was written.

## Verdict: APPROVE (0 findings that need a change; 1 nit)

## What was checked, and matched
- Types and defaults match the spec exactly: `tap_t` fields and order (`int16_t base[3]; uint8_t state, cnt, timer, primed`), `TAP_THS 768`, `TAP_LIMIT 4`, `TAP_LATENCY 16`, `TAP_WINDOW 48`, all overridable with `#ifndef`.
- Per-sample arithmetic: priming copies the first sample into `base` so hp = 0; `hp = s - base` is computed with the base from before the update, then `base += hp / 8` (C99 truncation toward zero); `|hp| <= 4095` fits `int16_t` and `-hp` cannot overflow; `mag` is the max of the three absolute values; `above = mag >= TAP_THS`.
- State machine against spec section 5, state by state:
  - IDLE: above -> TAP1, cnt = 1.
  - TAP1: above -> cnt++, `cnt > LIMIT` -> QUIET; below -> LATENCY with timer = 0.
  - LATENCY: timer++, `>= LATENCY` -> WINDOW with timer = 0 (above/below ignored).
  - WINDOW: above -> TAP2 with cnt = 1 (checked before the timer counts); else timer++ and `>= WINDOW` -> IDLE.
  - TAP2: above -> cnt++, `> LIMIT` -> QUIET; below -> IDLE and return true.
  - QUIET: not above -> IDLE. Every other path returns false. `cnt` cannot wrap (it leaves the counting states once it passes LIMIT) and `timer` is bounded by 48.
- 16-bit `int` safety: all arithmetic is `int16_t` with explicit casts, comparisons use `(int16_t)TAP_THS`; no shift, no unsigned/signed mixing. `-Wconversion` is clean in the host build.
- Course rules: C99, fixed-width types, no float/malloc/delay, doc comments (purpose, args, return) on `tap_init`/`tap_feed` in the header, AI markers on both files, AI_USAGE row at line 707, 10 bytes of state as the header claims. The ST AN3308 reference is cited in the file comment (no code was borrowed).
- Test I ran against the real code: `cd firmware/test/tap && make build/test_tap_host && ./build/test_tap_host` -> `TAP SUITE PASS: 33217 checks, 46008 samples, 0 failures`.

## Findings

| ID | Severity | file:line | Finding |
|----|----------|-----------|---------|
| F1 | nit | firmware/src/tap.h:19-30 | The overridable macros are not range-checked. `TAP_LIMIT`, `TAP_LATENCY` and `TAP_WINDOW` are compared as `uint8_t`, so a bench override above 255 would silently truncate (e.g. `-DTAP_WINDOW=300` becomes 44), and `TAP_THS` above 32767 would wrap in the `(int16_t)` cast. Suggested fix: add `#if TAP_LIMIT > 254 || TAP_LATENCY > 255 || TAP_WINDOW > 255 || TAP_THS > 4095 #error ...`. Not a defect at the shipped values. |

## Open questions
None for this ticket. (The behaviour across a FIFO-overflow gap is a GLUE-1R question, see GLUE-1R F5.)
## Resolution (main agent, 2026-12-02)
- F1 fixed: `tap.h` now rejects out-of-range overrides with `#error` (TAP_THS 1..4095, TAP_LIMIT 1..254,
  TAP_LATENCY and TAP_WINDOW 1..255); checked that `-DTAP_LIMIT=300` stops the build.
- Re-run after fixes: tap suite 33217 checks (default) and 31830 (override) PASS (host).
<!-- [END AI-GENERATED] -->
