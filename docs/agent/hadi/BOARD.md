# Sprint board for hadi's agent team

> The main agent is the scrum master (AGENTS.md §6). Update this file every time a subagent
> is assigned work, reports back, or gets blocked. It has to make sense to a fresh session
> with no chat history.

## Environment
**Cloud session (2026-11-14, Linux, branch `claude/optimistic-meitner-67qdon`):** gcc/clang, python3 + numpy 2.5.3, make.
**No XC16 and no MDB simulator** (both are only on Hadi's Mac; the proxy blocks microchip.com). Simulator and XC16 checks are queued for the Mac.
Git name for agent commits: `Hadi Ahmad (Claude)` (Hadi, 2026-11-14). Agents may push, open PRs and merge after review (Hadi, 2026-11-14).

**Hadi's Mac (verified 2026-11-14):**
- XC16 v2.10: `/Applications/microchip/xc16/v2.10/bin/xc16-gcc -mcpu=24FJ64GA002`. Compiles and links. ✅
- MPLAB X v6.35 simulator: `/Applications/microchip/mplabx/v6.35/mplab_platform/bin/mdb.sh`. Headless use not yet proven (S1-4).
- Host tools: Apple clang 16, python 3.12 + numpy 1.26, make. arm64 macOS.
- Git: branch `main` on GitHub. Superseded: agents may now push, open PRs and merge after review (Hadi's decision, 2026-11-14).

## Working rules (Hadi's decisions, 2026-11-14)
- New subagents run in **git worktrees** (`isolation: worktree`), each committing on its own branch.
- The main agent merges a branch only after the ticket is done: tests it ran itself pass, and review findings are resolved.
- Work that predates worktree mode, and has not been reviewed yet, stays uncommitted in the main checkout until its review passes. Then the main agent commits it on `master`.

## Roster
_Agent IDs only work inside the session that started them. After a handoff, start new subagents and give them the ticket and its files._

| Name | Model | Role | Ticket | Status |
|------|-------|------|--------|--------|
| research-sensor | Sonnet 5.5 / medium | researcher | S1-1 | done |
| review-3 | Sonnet 5.5 / medium (worktree) | fact-checker | S1-1R | done |
| spike-features | Sonnet 5.5 / medium | implementer | S1-2 | done |
| test-features (S1) | Sonnet 5.5 / medium (worktree) | tester | S1-2T | done |
| review-1 | Sonnet 5.5 / medium (worktree) | reviewer | S1-2R | done |
| research-quant | Sonnet 5.5 / medium | researcher | S1-3 | done |
| review-2 | Sonnet 5.5 / medium (worktree) | fact-checker | S1-3R | done |
| spike-sim | Sonnet 5.5 / medium | implementer | S1-4 | done |
| review-4 | Sonnet 5.5 / medium (worktree) | reviewer / tester | S1-4R | done |
| research-display | Sonnet 5.5 / medium | researcher | S1-5 | done |
| review-5 | Sonnet 5.5 / medium (worktree) | fact-checker | S1-5R | done |
| sheet-writer | Sonnet 5.5 / medium (worktree) | integrator | S1-8 | done |
| impl-guard, qa-guard | - | - | S1-6 | retired (scrapped) |
| review-6 | Sonnet 5.5 / medium (worktree) | fact-checker | S2-0R | done |
| research-uart (2 instances) | Sonnet 5.5 / medium (worktree) | researcher / spike | S2-1, S2-1F | done |
| review-7 | Sonnet 5.5 / medium (worktree) | reviewer | S2-1R | done |
| research-trigger (2 instances) | Sonnet 5.5 / medium (worktree) | researcher / spike | S2-2, S2-2F | done |
| review-12 | Sonnet 5.5 / medium (worktree) | reviewer | S2-2R | done |
| impl-features | Sonnet 5.5 / medium (worktree) | implementer | 3.3 | done |
| test-features | Sonnet 5.5 / medium (worktree) | tester | 3.3T | done |
| review-8 | Sonnet 5.5 / medium (worktree) | reviewer | 3.3R | done |
| impl-mlp | Sonnet 5.5 / medium (worktree) | implementer | 3.4 | done |
| test-mlp | Sonnet 5.5 / medium (worktree) | tester | 3.4T | done |
| review-9 | Sonnet 5.5 / medium (worktree) | reviewer | 3.4R | done |
| impl-classify | Sonnet 5.5 / medium (worktree) | implementer | 3.5, 3.6 | done |
| test-classify (2 instances) | Sonnet 5.5 / medium (worktree) | tester | 3.5T/3.6T, SW-2b | SW-2b in progress |
| review-10 | Sonnet 5.5 / medium (worktree) | reviewer | 3.5R | done |
| fix-classify | Sonnet 5.5 / medium (worktree) | fix round | 3.5F | done |
| impl-wp2 (2 instances) | Sonnet 5.5 / medium (worktree) | implementer | W2-1, W2-1F | done |
| review-11 | Sonnet 5.5 / medium (worktree) | reviewer | W2-1R | done |
| impl-e2e (2 instances) | Sonnet 5.5 / medium (worktree) | implementer | 3.8, 3.8F | 3.8F in progress (resumed after API limit) |
| review-13 | Sonnet 5.5 / medium (worktree) | reviewer | 3.8R | done |
| impl-capture | Sonnet 5.5 / medium (worktree) | implementer | WP1-a | done |
| test-capture (2 instances) | Sonnet 5.5 / medium (worktree) | tester | WP1-aT, WP1-aT2 | done |
| review-15 | Sonnet 5.5 / medium (worktree) | reviewer | WP1-aR | done |
| fix-capture | Sonnet 5.5 / medium (worktree) | fix round | WP1-aF | done |
| impl-lis3dh | Sonnet 5.5 / medium (worktree) | implementer | WP1-b | done |
| test-lis3dh (3 instances) | Sonnet 5.5 / medium (worktree) | tester | WP1-bT, -bT2, -bT3 | WP1-bT3 in progress |
| fix-lis3dh (2 instances) | Sonnet 5.5 / medium (worktree) | fix round | WP1-bF, -bF2 | WP1-bF2 in progress |
| review-18 | Sonnet 5.5 / medium (worktree) | reviewer | WP1-bR | done |
| impl-display | Sonnet 5.5 / medium (worktree) | implementer | WP4-a | done |
| test-display | Sonnet 5.5 / medium (worktree) | tester | WP4-aT | done |
| review-14 | Sonnet 5.5 / medium (worktree) | reviewer | WP4-aR | done |
| fix-display | Sonnet 5.5 / medium (worktree) | fix round | WP4-aF | done |
| impl-train (2 instances) | Sonnet 5.5 / medium (worktree) | implementer | W2-2, W2-2F | done |
| review-16 | Sonnet 5.5 / medium (worktree) | reviewer | W2-2R | done |
| sweep-1 | Sonnet 5.5 / medium (worktree) | fix round | SW-1 | done |
| fix-knn | Sonnet 5.5 / medium (worktree) | fix round | SW-2a | done (branch, waits for SW-2b) |
| review-17 | Sonnet 5.5 / medium (worktree) | pre-merge reviewer | PR-2R | done: MERGE AFTER FIXES |
| test-mpu6050 | Sonnet 5.5 / medium (worktree) | tester | MPU-1T | done (merged 2026-12-02) |
| test-tap | Sonnet 5.5 / medium (worktree) | tester | TAP-1T | done (merged 93e216c) |
| test-gesture | Sonnet 5.5 / medium (worktree) | tester | GLUE-1T | done (merged 2026-12-02) |
| review-mpu | Sonnet 5.5 / medium (main checkout, read-only except its 3 review files: it must see the uncommitted main.c) | reviewer | MPU-1R, TAP-1R, GLUE-1R | done |
| test-mpu6050-2 | Sonnet 5.5 / medium (main checkout, writes only firmware/test/mpu6050/**) | tester | MPU-2T | done |

## Sprint 0: Framework (carried over)
| ID | Title | Assignee | Status | Notes |
|----|-------|----------|--------|-------|
| S0-1 | Add shared git remote | Hadi | done | Don't interact with the remote yet |
| S0-4 | Fill in the unknowns (pins, I2C bus and address, bulb method, deadlines) | Hadi | backlog | XC16 version is now known: v2.10. The S1 proposals will narrow the rest down to concrete questions |

## Sprint 1: Contract proposals and verification setup (started 2026-11-14)
**Goal:** every contract C1–C7 is written up so Hadi can decide it quickly (options plus a
recommendation), the PIC24 simulator can run tests headlessly, and the write guard is in place.
**Out of scope:** product code. Spikes are throwaway prototypes in `docs/agent/hadi/spikes/`.

| ID | Title | Assignee | Status | Writes to | Follow-up tickets |
|----|-------|----------|--------|-----------|-------------------|
| S1-1 | Proposals C1 (capture buffer) and C6a (sensor and I/O pins) | research-sensor | **done**, merged `9b4a6a5`. Adds the drain-loop rule, a capture-path RAM total of 1188 B, the required config-word list, and the WS2812 pin conflict flagged for Hadi | `proposals/C1_*.md`, `proposals/C6a_*.md` | S1-1R: fact-check against the datasheets |
| S1-2 | Spike: bit-exact integer features in Python and C, plus the C3 proposal | spike-features | **done**, merged `9c8a414`. Main agent reran: all 6 energy variants PASS, QA OVERALL PASS, XC16 clean. Recommends isqrt energy; the default stays at shift 11 until Hadi decides (D4) | `spikes/features/**`, `proposals/C3_*.md` | S1-2T: independent tests written from the spec · S1-2R: review |
| S1-3 | Proposals C4 (model header and quantization) and C5 (classifier output) | research-quant | **done**: all 15 review findings fixed and merged. Main agent reran: ALL PASS, with float-vs-int agreement at 99.3% when training on x8 directly. Ready for Hadi's decisions | `proposals/C4_*.md`, `proposals/C5_*.md`, `spikes/quant/**` | S1-3R: review |
| S1-4 | Spike: run the MDB simulator headlessly, read results back, count cycles | spike-sim | **done**: checks breakpoint order (exit code 7), uses a temp dir per run, `make demo` asserts 1130 cycles, `make selftest` passes. Main agent did NOT rerun the selftest | `spikes/sim/**` | S1-4R: reproduce from the README |
| S1-5 | Proposals C6b (display and bulb) and C7 (resource budget) | research-display | **done**, merged `d822a43`. RAM is 3,660 B (44.7%). Flash is 21.9 KB (33.5%) without persistence, or 28.0 KB with 4-block persistence | `proposals/C6b_*.md`, `proposals/C7_*.md` | S1-5R: fact-check |
| S1-6 | ~~Write-guard hook~~ | - | **scrapped** by Hadi (git history is the accountability). A no-op stub stays in local `.claude/hooks/` (git-excluded) until this session ends; delete it afterwards | `.claude/**`, `.gitignore` | S1-6T: test suite · S1-6R: review |
| S1-8 | Compile one decision sheet from all 7 proposals and 5 reviews | sheet-writer | **done**: `DECISION_SHEET.md`; checked by the main agent and by review-6 (S2-0R: accurate with errata) | `DECISION_SHEET.md` | S2-0R |
| S1-7 | Hadi decides C1–C7, and the decisions go into `docs/agent/CONTRACTS.md` | main + Hadi | **done** 2026-11-14 (Part A + B1-B11 accepted; see Sprint 2) | top-level docs | – |

Paths are relative to `docs/agent/hadi/` unless they start with `.`.
**AI_USAGE.md:** subagents don't write to it, to avoid several of them writing at once.
The main agent adds rows from their reports.

## Sprint 2: verified decision round, C2, first product code (started 2026-11-14, cloud session)
**Goal:** the decision sheet is verified, Hadi's decisions are in `docs/agent/CONTRACTS.md`, C2 is proposed, and
host-tested product code exists for every module the locked contracts allow (3.3-3.6, 3.8, WP2 references).
**Out of scope:** anything that needs XC16, the simulator or hardware (queued for Hadi's Mac / bench).
**Merge flow:** subagent worktree branch → main agent reruns tests, reads diff → merge into session branch → push.
At the sprint boundary: PR session branch → `main`, reviewed by a Sonnet reviewer that wrote none of it, then merged.

| ID | Title | Assignee | Status | Writes to | Follow-up tickets |
|----|-------|----------|--------|-----------|-------------------|
| S2-0a | Rerun all host test suites | main | **done**: all PASS | – | – |
| S2-0b | Rerun `make selftest` (spikes/sim) | Hadi (Mac) | **blocked**: needs XC16 + MDB | – | – |
| S2-0c | Main agent checks DECISION_SHEET | main | **done**: accurate; C3 4-MIPS erratum | – | S2-0R |
| S2-0R | Independent fact-check of DECISION_SHEET | review-6 | **done**, merged: ACCURATE WITH ERRATA (0 high, 7 medium); none changes Hadi's answers | `reviews/S2-0R.md` | – |
| S1-7 | Hadi decides C1-C7 | main + Hadi | **done**: Part A + B1-B11 accepted; `docs/agent/CONTRACTS.md` written; PLAN adopted; repo layout decided | top-level docs | – |
| S2-1 | C2 UART proposal + framing spike | research-uart | **done**, merged; `make test` ALL PASS (main reran) | `proposals/C2_*.md`, `spikes/uart/**` | S2-1R, S2-1F |
| S2-1R | Review C2 | review-7 | **done**, merged: APPROVE WITH NITS (0 high, 10 medium) | `reviews/S2-1R.md` | – |
| S2-1F | C2 fix round (main-agent rulings on F-02..F-10) | research-uart (2nd instance) | **done**, merged; ALL PASS (main reran). **Waiting for Hadi (open_questions Q1)** | same as S2-1 | – |
| S2-2 | Trigger rule proposal C1b + spike | research-trigger | **done**, merged; ALL PASS (main reran) | `proposals/C1b_trigger.md`, `spikes/trigger/**` | S2-2R, S2-2F |
| S2-2R | Review trigger proposal | review-12 | **done**, merged: REQUEST CHANGES (code defaults S4/300 mg ≠ proposal S3/250 mg; tremor re-arm; unsourced numbers; saturation) | `reviews/S2-2R.md` | – |
| S2-2F | Trigger fix round | research-trigger (2nd instance) | **done**, merged; ALL PASS (main reran); defaults = proposal (S3, 250 mg). **Waiting for Hadi (Q2, Q3)** | same as S2-2 | – |
| S2-3 | Repo skeleton + sim16 16-bit-int harness (avr-gcc + simavr) | main | **done**; `common.mk` now searches IMPL_DIR first (3.3R L1) | `Makefile`, `firmware/test/{common.mk,sim16}` | – |
| 3.3 / 3.3T | `features.c` + `tools/features_ref.py` / features suite | impl-features / test-features | **done**, merged | `firmware/src/features.*`, `tools/features_ref.py`, `firmware/test/features/**` | – |
| 3.3R | Review 3.3 + 3.3T | review-8 | **done**, merged: APPROVE WITH NITS (0 high, 0 medium, 5 low); 9/9 logic mutations caught | `reviews/3.3R.md` | low items in backlog |
| 3.4 / 3.4T | `mlp.c` / mlp suite | impl-mlp / test-mlp | **done**, merged; main fixed `-I`→`-iquote` in run_tests.py | `firmware/src/mlp.*`, `firmware/test/mlp/**` | – |
| 3.4R | Review 3.4 + 3.4T | review-9 | **done**, merged: APPROVE WITH NITS; F1 (marker form) fixed by main; F4 (GM_FEATURE_VERSION == FEATURES_VERSION assert) goes to 3.7 | `reviews/3.4R.md` | – |
| 3.5/3.6 + T | `classify.c`, `knn.c`, `gesture_ids.h` / classify suite | impl-classify / test-classify | **done**, merged; knn RAM 1216 B (= C7 budget) | `firmware/src/{knn,classify,gesture_ids}.*`, `firmware/test/classify/**` | – |
| 3.5R | Review classify/knn | review-10 | **done**, merged: APPROVE WITH NITS (untested -2 import path, missing docstrings) | `reviews/3.5R.md` | 3.5F |
| 3.5F | classify/knn fix round (docs + -2 tests) | fix-classify | **done**, merged (96 metadata import cases; firmware/src object code byte-identical). F4 (knn_import ignores non-zero unused slots / NULL) → backlog | `firmware/test/classify/**`, doc comments | – |
| W2-1 | `tools/infer_ref.py` + `tools/export_model.py` | impl-wp2 | **done**, merged; selftest PASS | `tools/**` | W2-1R, W2-1F |
| W2-1R | Review tools | review-11 | **done**, merged: APPROVE WITH NITS; **0 mismatches / 3000** C mlp vs infer_ref | `reviews/W2-1R.md` | – |
| W2-1F | Tools fix round | impl-wp2 (2nd instance) | **done**, merged; selftest PASS also under -O; e2e PASS. Raised Q4, Q5 (contract wording) | `tools/**` | – |
| 3.8 | End-to-end bit-exact harness (C vs tools, host + sim16) | impl-e2e | **done**, merged: **gate G2 met** (every stage, 3 exporter models, host + sim16); all 5 suites PASS (main reran) | `firmware/test/e2e/**` | 3.8R |
| 3.8R | Review e2e harness | review-13 | **done**, merged: APPROVE WITH NITS (4 medium: boundary coverage incidental, skewed models, few sim16 windows) | `reviews/3.8R.md` | 3.8F |
| W2-2 | `tools/train.py` + `tools/synth_dataset.py` | impl-train | **done**, merged; main reran selftest + full run (seed 7): integer path 100 % on synthetic, header compiles for sim16 | `tools/{train,synth_dataset}.py` | W2-2R |
| W2-2R | Review training pipeline | review-16 | **done**, merged: 0 high, 5 medium (val set both selects and reports; class-0 separable by orientation). Raised Q6 | `reviews/W2-2R.md` | W2-2F |
| W2-2F | 3-way split, auto grouping, synth fixes | impl-train (2nd instance) | **done**, merged; `--fallback-set val` default pending Q6 | `tools/{train,synth_dataset}.py` | – |
| SW-1 | Low findings of 3.3R/3.4R | sweep-1 | **done**, merged (found + fixed a test-generator corner bug) | tests, comments | – |
| PR-2R2 | Delta pre-merge review (22 commits since PR-2R) | review-19 | **done**: MERGE (0 blockers, 0 majors; minors d-1, d-3, d-4, d-5 fixed) | `reviews/PR-2R2.md` | merge if MERGE |
| PR-3 | Sprint 3-4 PR to `main` (hadiahmad06/microcontrollers-project#2) | main + review-21 | **MERGED** 2026-11-15 as `c82ad0a` after PR-3R (merge after fixes; docs-only fixes applied) and a clean run | `reviews/PR-3R.md` | – |
| PR-2 | Sprint-2 PR to `main` (hadiahmad06/microcontrollers-project#1) | main + review-17, review-19 | **MERGED** 2026-11-15 as `4cc0fe2` after PR-2R (merge after fixes; fixed) and PR-2R2 (MERGE) and a clean run at `fadde74` | `reviews/PR-2R.md`, `reviews/PR-2R2.md` | – |
| WP1-bR | Review lis3dh driver (missing review ticket found by main) | review-18 | **done**, merged: APPROVE WITH NITS (0 high, 4 medium); all 256 FIFO_SRC values bounded | `reviews/WP1-bR.md` | WP1-bF2, WP1-bT3 |
| WP1-bF2 | lis3dh: address reset on failure, pre-init guards, power-down on failure, comments; main-agent ruling: only sign == -1 negates (WP1-bT3) | fix-lis3dh (2nd instance) | **done**, merged; main fixed sign check to == -1 (ruling) | `firmware/src/lis3dh.*` | – |
| WP1-bT3 | lis3dh tests: stop at first fault, guards, NULL tables, R5 both ways | test-lis3dh (3rd instance) | **done**, merged; lis3dh suite PASS on the real driver | `firmware/test/lis3dh/**` | – |
| SW-2a | knn_import: reject non-zero unused slots, NULL buffers (ruling, 3.5R F4) | fix-knn | **done**, merged | `firmware/src/knn.*` | SW-2b |
| SW-2b | classify suite: F4 ruling, -128 inputs, conf edges (3.5R F4-F6) | test-classify (2nd instance) | **done**, merged; classify suite PASS on host + sim16 | `firmware/test/classify/**` | – |
| 3.8F | e2e directed boundary coverage | impl-e2e (2nd instance) | **done**, merged: every boundary hit on purpose on host + sim16; 4 models incl. a tie model; 5/5 mutations caught | `firmware/test/e2e/**` | – |
| 3.7 | `gesture.c` public API (8 functions); design note `proposals/API_glue.md` | – | backlog: needs WP1 driver (`lis3dh.c`, capture state machine), the trigger decision (Q2) and C2 (Q1) for `gesture_stream_raw` | `firmware/src/gesture.*` | – |
| WP1-a | `capture.c`: ring, window cut, overrun policy, buffer lock | impl-capture | **done**, merged; ruling: IDLE pushes enter the ring, disarm keeps it | `firmware/src/capture.*` | WP1-aR |
| WP1-aT | Capture suite (host + sim16) | test-capture | **done**, merged: real capture.c matches 477,753 host + 38,463 sim16 lines | `firmware/test/capture/**` | – |
| WP1-aR | Review capture | review-15 | **done**, merged: 0 high, 5 medium (ring ruling not pinned; glue needs bool returns R-2/R-3, adopted as rulings) | `reviews/WP1-aR.md` | WP1-aF, WP1-aT2 |
| WP1-aF | capture: bool returns (R-2, R-3) + docs | fix-capture | **done**, merged | `firmware/src/capture.*` | – |
| WP1-aT2 | capture suite: pin ring ruling, assert returns | test-capture (2nd instance) | **done**, merged: 603k host + 208k sim16 lines; m4/m5 now caught | `firmware/test/capture/**` | – |
| WP4-a | `display.c` + `icons.c` (no asm) | impl-display | **done**, merged; main applied ruling: out-of-range `display_get` leaves rgb unchanged (briefs had disagreed) | `firmware/src/{display,icons}.*` | WP4-aR |
| WP4-aT | Display suite (host + sim16) | test-display | **done**, merged; display suite PASS (6 suites total) | `firmware/test/display/**` | – |
| WP4-aR | Review display | review-14 | **done**, merged: 0 high, 2 medium (icon identity untested, doc comments) | `reviews/WP4-aR.md` | WP4-aF |
| WP4-aF | display docs + icon identity snapshot test | fix-display | **done**, merged (objects byte-identical) | `firmware/src/{display,icons}.*` (docs), `firmware/test/display/**` | – |
| WP1-b | `lis3dh.c` over an I2C HAL | impl-lis3dh | **done**, merged; suite PASS | `firmware/src/{lis3dh,lis3dh_hal,board_axes}.*` | WP1-bF, review |
| WP1-bT | Fake LIS3DH + driver suite | test-lis3dh | **done**, merged; found a stall: full FIFO reported as FSS=0+OVRN | `firmware/test/lis3dh/**` | – |
| WP1-bF | Driver: FSS=0+OVRN+!EMPTY means 32 unread (ruling R1) | fix-lis3dh | **done**, merged; stall gone | `firmware/src/lis3dh.c` | – |
| WP1-bT2 | Assert rulings R1-R5 | test-lis3dh (2nd instance) | **done**, merged; real driver 0 failures | `firmware/test/lis3dh/**` | WP1-bR (backlog) |
| WP4-b | WS2812 asm bit-bang + chunked masking | – | blocked: needs XC16 (Mac) and a scope | – | – |

**Lessons (this sprint):** keep a subagent's worktree until its fix round is done (removing it made research-uart unresumable).
Two container restarts (2026-11-14) killed pending question dialogs and made running agents unresumable: decisions now also go to `open_questions.md`; fix rounds start fresh instances that work from the review file.
simavr splits UART lines longer than 255 characters: test drivers print short lines.

## Sprint 3: integration de-risking while Hadi's decisions are pending (started 2026-11-15)
**Goal:** prove the glue between the tested modules on continuous synthetic streams, so 3.7 (`gesture.c`) is fast once
Q1/Q2 are answered. **Out of scope:** product code that depends on Q1/Q2 (trigger module, C2 TX pump, gesture.c).
**Base:** the session branch was fast-forwarded to merged `main` (`4cc0fe2`).

| ID | Title | Assignee | Status | Writes to | Follow-up tickets |
|----|-------|----------|--------|-----------|-------------------|
| S3-1 | Integration spike: fake LIS3DH → drain → trigger spike → capture → features → MLP → k-NN → decision, on continuous synthetic streams; host + sim16; Python cross-check | spike-integration | **done**, merged: host == sim16, Python == C; 92-96 % detection (synthetic); found the overrun-order bug in API_glue.md (fixed in the note), k-NN gate data (Q8) | `spikes/integration/**` | findings → 3.7 brief |

**Sprint 3 stopping point (2026-11-15):** further product work needs Q1/Q2. Findings are in `proposals/API_glue.md` and `open_questions.md` (Q2 data, Q8).

## Sprint 4: course deliverables that need no decisions (started 2026-11-15)
| ID | Title | Assignee | Status | Writes to | Follow-up tickets |
|----|-------|----------|--------|-----------|-------------------|
| S4-1 | Consolidated citations list (AGENTS.md §7 "cite ... in the docs") | doc-citations | **done**, merged: 20 sources + provenance; 11 gaps |  `CITATIONS.md` | – |
| S4-2 | Project report draft (PLAN WP5) | doc-report + main | **done**: the agent's Write was refused by a harness rule for subagent report files; it returned sourced facts and the main agent wrote the file (numbers re-checked) | `REPORT_DRAFT.md` | Hadi edits |
| S4-3 | Review of the S3-1 integration spike and its findings | review-20 | **done**, merged: PARTLY SUPPORTED (0 high, 3 medium: hit-window cap hides late triggers; Q8 denominator; spike defaulted to the superseded overrun order) → all three fixed by main | `reviews/S4-3R.md` | – |
| SW-3 | Citation comments in code per CITATIONS.md gaps (comments only, cmp/AST-verified) | sweep-3 | **done**, merged: gaps 1-3, 5-7 closed; objects byte-identical (main re-verified 4 modules) | comments in firmware/src, tests, tools | – |

## Sprint 5: train/serve skew (started 2026-11-15)
| ID | Title | Assignee | Status | Writes to | Follow-up tickets |
|----|-------|----------|--------|-----------|-------------------|
| W2-3 | Onset-jitter augmentation (opt-in, default byte-identical) + side-by-side evaluation in the integration spike (S3-1 finding 5) | impl-train (3rd instance) | **done**, merged: +5/+6 pts end to end (synthetic); main re-verified hash (seed 4) and the spike | `tools/synth_dataset.py`, `tools/README.md`, `spikes/integration/**` | W2-3R |
| W2-3R | Review W2-3 | review-22 | **done**: MERGE (0 blockers, 0 majors; wording minors F1, F2, F5 fixed) | `reviews/W2-3R.md` | PR-4 |

## Sprint 6: training pipeline to real data (started 2026-11-16, session branch `claude/serene-euler-ax5wpx`)
**Goal (Hadi, 2026-11-16: "prioritize the training pipeline"):** Hadi can flash a recording build, record labelled
windows on a PC, merge sessions and train. Open questions are **working assumptions** (`docs/agent/WORKING_ASSUMPTIONS.md`),
so T-trig / T-c2tx / 3.7 are no longer blocked. Specs + briefs: `docs/agent/hadi/briefs/` (COMMON.md, W2-4_spec.md,
T-trig_spec.md, T-c2tx_spec.md). Subagent budget ~60 tool calls each (Hadi: "prevent rumination").

| ID | Title | Assignee | Status | Writes to | Follow-up tickets |
|----|-------|----------|--------|-----------|-------------------|
| W2-4 | PC tools: `c2_proto.py`, `recorder.py`, `fake_wand.py`, `dataset_tool.py`, `gesture_labels.py`, `RECORDING.md` | impl-rec | **done**, merged: S5 pipeline + corrupt + pty checks pass; main reran selftests | `tools/…` | W2-4T, W2-4R |
| W2-4T | Tests from spec (independent oracle) | test-rec | **done**, merged: 47 tests, 46 passed on first run; 1 real tool bug (fake_wand count at --corrupt 0) fixed by main `81c2d7e`; ALL PASS | `tools/tests/**` | – |
| W2-4R | Review W2-4 + W2-4T | review-23 | **done**, merged: MERGE AFTER FIXES (F1 stray Enter mislabels HIGH, F2 empty OUT after failure HIGH, F3-F9, F11) → W2-4F (impl-rec 2nd, after W2-6) + W2-4TF (test-rec: done on branch `worktree-agent-a4722bfc32e814f46` `db62afc`, 4 new tests fail until W2-4F lands; merge both together) | `reviews/W2-4R.md` | – |
| T-trig ✅ | `firmware/src/trigger.*` + `tools/trigger_ref.py` (EMA-L1, S=3) | impl-trigger | **done**, merged `f7fb33f`: C == Python on 300/300 streams, == spike indices on 240; main reran selftest | `firmware/src/trigger.*`, `tools/trigger_ref.py` | T-trigT, T-trigR |
| T-trigT | Trigger suite host + sim16, standin | test-trigger | **done**, merged: real impl PASS host (3 seeds) + sim16 + trigger_ref cross-check (main reran); 9 mutants caught | `firmware/test/trigger/**` | – |
| T-trigR | Review trigger | review-24 | **done**, merged: MERGE AFTER FIXES (docs F1-F4) → T-trigF **done**, merged (objects byte-identical; suite PASS, main reran) | `reviews/T-trigR.md` | – |
| T-c2tx | `firmware/src/c2_stream.*` incremental TX pump | impl-c2tx | **done**, merged `be8c18e`: bytes == spike on 383 frames; avr sizeof 27 B, .text 1656 B (avr); main read diff | `firmware/src/c2_stream.*` | T-c2txT, T-c2txR |
| T-c2txT | C2 TX suite host + sim16, standin | test-c2tx | **done**, merged: real impl PASS host + sim16 (main reran); 10/10 mutants caught | `firmware/test/c2_stream/**` | – |
| T-c2txR | Review C2 TX | review-25 | **done**: MERGE AFTER FIXES. Ruling F1: keep `const int16_t (*)[3]`, callers cast (gesture.c told); F3 speed/size restructure, F5 doc line, F6 oracle note → SW-4 backlog | `reviews/T-c2txR.md` | – |
| W2-5 | train.py multi-file + grouping, `evaluate_model.py`, opt-in roll/gain augmentation (spec `briefs/W2-5_spec.md`) | impl-train (4th) | **done**, merged: default header sha256 unchanged; selftests PASS (main reran) | `tools/train.py`, `tools/evaluate_model.py`, README | W2-5T (test-train: merged, 21/24 vs real code; fix rounds W2-5F tool ruling R2-a 'accuracy after rejection over all accepted windows', W2-5TF two test rulings, in progress), W2-5R |
| PR-4 | Sprint 6 PR to `main` (hadiahmad06/microcontrollers-project#4) | main + review-30 | open; pre-merge review PR-4R in progress | `reviews/PR-4R.md` | merge if MERGE |
| SW-4 | Sweep: c2_stream F3 restructure (header bytes in head[], flat sample index, run CRC; ~40 cyc/byte, pump .text about halved) + F5/F6 doc notes (T-c2txR); main loop must reach the pump within ~11 ms (128 B TX ring) → note in HAL README | – | backlog | `firmware/src/c2_stream.*`, tests notes | – |
| W2-6 | Continuous SAMPLES recording + offline trigger cut (spec `briefs/W2-6_spec.md`) | impl-rec (2nd) | **done**, merged with W2-4F + W2-4TF (recording suite ALL PASS) and W2-6T (22/24; rulings → W2-6F tool may overwrite --out, W2-6TF test reads JSON marks; both **done**, merged; test_stream ALL PASS (26 tests, main reran)); W2-6R review-29 done: MERGE AFTER FIXES → W2-6F2 + W2-6TF2 merged → W2-6F3 (piped --input idles) **done**, merged; all suites PASS (main reran); W2-6 ✅; W2-5R review-27 **done**: MERGE AFTER FIXES (F1 silent subject leak, F2 stratified fallback leak, F3 vacuous collision test, F4-F7) → W2-5F2 + W2-5TF2 **done**, merged; test_train_real ALL PASS (main reran); W2-5 ✅ | `tools/…` | T, R |
| 3.7 | `gesture.c` glue (spec `briefs/3.7_spec.md`), host-tested with fake LIS3DH + fake port | impl-gesture | **done** (3.7T merged: 219 checks PASS, 11 suites PASS; rulings 3.7T-1/-2 favour impl; 3.7R review-28 done: MERGE AFTER FIXES → 3.7F (OVR placement, chunk reset, pump before continued drain) + 3.7TF (set_trigger, stream-off, bus-error tests) **done**, merged; 271 checks, 11 suites PASS (main reran); 3.7 ✅), merged `1668941`: scratch e2e == trigger_ref + infer_ref on 10 gestures, bring-up 201 contiguous chunks; bss 160 B avr incl. trigger_t/x8/c2_tx; `make test` 10 suites PASS (main reran). 3.7T test-gesture in progress | `firmware/src/gesture.*` | 3.7T, 3.7R |
| HAL | PIC24 HAL + `firmware/app/main_record.c` + Mac `firmware/build/Makefile` + `gesture_port.h` (spec `briefs/HAL_spec.md`); UNVERIFIED until Hadi builds with XC16 | impl-hal | **done**, merged: `make -C firmware/build check` OK (mock only); list of unsure register names in `firmware/hal/pic24/README.md` | `firmware/{hal,app,build}/**`, `firmware/src/gesture_port.h` | HAL-R (review-26: **done**, MERGE AFTER FIXES: F1 POSCMOD high; F3-F8, F10 → HAL-F **done**, merged `5548052`; check OK) |

## Sprint 7: bench bring-up (started 2026-11-18, branch `claude/rgb-led-accelerometer-netlist-5dd65b`)
| ID | Title | Assignee | Status | Writes to | Follow-up tickets |
|---|---|---|---|---|---|
| B7-1 | APP_MODE debug modes 0-4, WS2812 driver, HC-06 baud helper, no-INT2 overrule | main | review fixes in; awaiting bench test of modes 0/2/4 + HC-06 (TODO T-3: no separate test ticket) | `firmware/app/main.c`, `firmware/hal/pic24/ws2812_*`, `config_bits.c`, `models/gesture_model.h` | B7-1R |
| B7-1R | Review of PR #6 (hadiahmad06/microcontrollers-project#6) | review-31 | done: MERGE AFTER FIXES; F1-F6 fixed by main 2026-11-18, F7 n/a (human-written line) | `reviews/B7-1R.md` | none |

## Sprint 8: LIS3DH → MPU6050 swap (started 2026-12-02, branch `claude/rgb-led-accelerometer-netlist-5dd65b`)
Hadi's decision 2026-12-02 ("Make the swap. fully", overrule of CONTRACTS C0; software double tap; board DFRobot SEN0142).
Spec: `briefs/MPU_spec.md`. Toolchain on this Mac: host cc + XC16 v2.10; **no avr-gcc/simavr**, so sim16 halves are not run here.
| ID | Title | Assignee | Status | Writes to | Follow-up tickets |
|---|---|---|---|---|---|
| MPU-1 | `mpu6050.c/.h`, `mpu6050_hal.h`, `board_axes.h` types, PIC24 HAL rename | main | **done** (MPU-1T PASS, MPU-1R approve, XC16 0 warnings; bench pending T-4) | `firmware/src/mpu6050*`, `board_axes.h`, `firmware/hal/pic24/mpu6050_hal_pic24.c` | MPU-1T, MPU-1R |
| MPU-1T | Suite `firmware/test/mpu6050/`: fake MPU6050 register model, tests from spec §1-§4, spec stand-in | test-mpu6050 | **done** (16 groups, 226293 checks PASS on the real driver, host; 20/20 mutants caught; sim16 not run, no avr-gcc) | `firmware/test/mpu6050/**` | - |
| MPU-1R | Review of MPU-1 against spec, AGENTS.md, course rules | review-mpu | **done** (approve; F1 fixed, F2 kept by contract) | `reviews/MPU-1R.md` | - |
| TAP-1 | `tap.c/.h` software double tap (spec §5) | main | **done** (TAP-1T PASS, TAP-1R approve; TAP_THS tuning pending T-4) | `firmware/src/tap.*` | TAP-1T, TAP-1R |
| TAP-1T | Suite `firmware/test/tap/`: Python oracle `tap_ref.py`, directed + random vectors, stand-in | test-tap | **done** (merged 93e216c: 33217 checks default, 31830 override, 0 failures, host; 13/13 mutants caught) | `firmware/test/tap/**` | - |
| TAP-1R | Review of TAP-1 | review-mpu | **done** (approve; F1 fixed: #error range checks) | `reviews/TAP-1R.md` | - |
| GLUE-1 | gesture.c, gesture_port.h, PIC24 port/board, main.c, main_record.c onto MPU6050 + tap (spec §6) | main | **done** (GLUE-1T PASS 244 checks, GLUE-1R fixes applied; Q8/Q9 open for Hadi) | `firmware/src/gesture.*`, `gesture_port.h`, `firmware/hal/pic24/*`, `firmware/app/*` | GLUE-1T, GLUE-1R |
| GLUE-1T | Gesture suite onto a fake MPU6050 and software taps | test-gesture | **done** (244 checks, 0 failed on the real code, host; 4/4 mutants caught incl. tap latch read before capture_push) | `firmware/test/gesture/**` | - |
| GLUE-1R | Review of GLUE-1 | review-mpu | **done** (approve with fixes; F1-F4, F7 resolved; F5/F6 → open_questions Q8) | `reviews/GLUE-1R.md` | - |
| MPU-2 | Bench fix: reset the FIFO after a failed FIFO burst read (one I2C glitch made every later sample garbage); C1.6 extended, spec §4 amended | main | **done** (MPU-2T PASS on the real driver; gesture 244 PASS; MPLAB hex 15:12; bench re-test pending) | `firmware/src/mpu6050.*` | MPU-2T |
| MPU-2T | Update `test/mpu6050` drain bus-error tests to the amended §4, mutants | test-mpu6050-2 (fresh: test-mpu6050 could not be resumed, its worktree was removed) | **done** (226409 checks PASS real + stand-in; 11/11 mutants caught) | `firmware/test/mpu6050/**` | - |
| DOC-1 | Contracts (done 2026-12-02), READMEs, TODO T-1, schematic, MPLAB project, AI_USAGE, citations | main | in progress (contracts, READMEs, T-1/T-4, schematic J5 + netlist check, MPLAB lists, AI_USAGE, CITATIONS A12/A13 done; kicad/ and mplab-final-project.X/ are untracked, left for Hadi to commit) | docs, `kicad/`, `mplab-final-project.X/` | - |

## Sprint 9: APP_MODE 5, gyroscope + 6-axis Bluetooth (started 2026-12-02, same branch). Spec: `briefs/MODE5_spec.md`

| ID | Title | Assignee | Status | Writes to | Follow-up tickets |
|---|---|---|---|---|---|
| MPU-3 | `mpu6050_init_imu` / `mpu6050_drain_imu` (12-byte accel + gyro records, mode guard), spec §1 | main | **done** (MPU-3T PASS, MODE5-R approve; XC16 0 warnings; bench pending) | `firmware/src/mpu6050.*` | MPU-3T, MPU-3R |
| MPU-3T | Extend `firmware/test/mpu6050/` for §1: fake gyro FIFO, init_imu sequence, 12-byte drain, mode guard | test-mpu6050-3 | **done** (311429 checks PASS real + stand-in, run by main 2026-12-03; 29/29 mutants caught) | `firmware/test/mpu6050/**` | - |
| IMU-1 | `imu_fusion.c/.h` integer complementary filter, spec §2 | main | **done** (IMU-1T PASS, MODE5-R approve; XC16 0 warnings) | `firmware/src/imu_fusion.*` | IMU-1T, IMU-1R |
| IMU-1T | New suite `firmware/test/imu/`: Python reference model + C host test from spec §2 | test-imu | **done** (856300 checks PASS real + stand-in, run by main 2026-12-03; 16/17 mutants caught, 1 equivalent) | `firmware/test/imu/**` | - |
| APP5-1 | `main.c` APP_MODE 5 (display, 10 ms drain, 6-axis UART), MPLAB project gets imu_fusion.c; default APP_MODE 5 for the bench | main | **done** (MODE5-R fixes applied; modes 0/2/3/5 compile, 0 warnings; hex 2026-12-03 14:03; Hadi must add imu_fusion.c in the open MPLAB IDE; bench pending) | `firmware/app/main.c`, `mplab-final-project.X/nbproject/*` | APP5-1R |
| MODE5-R | Review of MPU-3, IMU-1, APP5-1 against spec, AGENTS.md, course rules | review-mode5 | **done** (approve with fixes; M1, N1-N5 fixed 2026-12-03; M2 bench note; N6 open) | `reviews/MODE5-R.md` | - |

## Backlog (later sprints)
Each implementation ticket gets its own test (T) and review (R) ticket, assigned to
different subagents from the implementer.

| ID | Title | Type | Depends on |
|----|-------|------|------------|
| C2 | UART raw-stream protocol proposal | research | C1 |
| 3.3 / 3.3T / 3.3R | `features.c` (promoted from the S1-2 spike) | impl / test / review | C1, C3 |
| 3.4 / 3.4T / 3.4R | `mlp.c` | impl / test / review | C4 |
| 3.5 / 3.5T / 3.5R | Reject logic | impl / test / review | 3.4, C5 |
| 3.6 / 3.6T / 3.6R | `knn.c` | impl / test / review | 3.3, C7 |
| 3.7 / 3.7R | `gesture.c` API | impl / review | 3.3–3.6 |
| 3.8 / 3.8R | Bit-exact harness (host and simulator) | impl / review | 3.3, 3.4, S1-4 |
| 3.9 | On-target verification on real hardware | Hadi + main | 3.8 |
| 3.10 | Cycles / RAM / flash measurement | Hadi | 3.9 |

## HANDOFF NOTES FOR THE NEXT SESSION (kept current by the main agent; newest state, 2026-11-16)
1. **Where things are:** Sprint 6 (training pipeline) runs on `claude/serene-euler-ax5wpx` (pushed; based on merged `main` 0cae026).
   Not yet PR'd to `main`. `make test` = 10 firmware suites (host + sim16), all PASS at `bbfdffd`. Python suites:
   `tools/tests/test_recording.py`, `tools/tests/test_train_real.py` (`ORIG_REF=e8a4291`).
2. **Hadi 2026-11-16:** open questions are NOT accepted but are working assumptions (`docs/agent/WORKING_ASSUMPTIONS.md`);
   prioritise the training pipeline; don't ask questions; resume after usage limits.
3. **Done this sprint:** T-trig, T-c2tx, W2-4 (recorder/decoder/fake wand/dataset tool), W2-5 (multi-file train,
   evaluate_model, augmentation), 3.7 gesture.c, HAL (PIC24, UNVERIFIED) + HAL-F. Reviews merged: T-trigR, T-c2txR,
   W2-4R, W2-5R, HAL-R.
4. **Open fix rounds / tickets:** W2-4F (in impl-rec 2nd, after W2-6) + W2-4TF (branch `worktree-agent-a4722bfc32e814f46`
   `db62afc`, merge together); W2-5F2 + W2-5TF2; 3.7T (test-gesture) then 3.7R; W2-6 + W2-6T then W2-6R; SW-4 backlog.
5. **Then:** PR session branch → `main` with a Sonnet pre-merge review; Hadi's Mac: `make -C firmware/build record.hex
   MODEL=...` (see `firmware/hal/pic24/README.md` checklist), flash, `tools/RECORDING.md`.
6. **Git identity:** author `Hadi Ahmad (Claude)` <Hadi's email> (Hadi's decision); committer `Claude <noreply@anthropic.com>`
   (a stop hook requires it; `git config committer.name/email`). Subagent branches are replayed onto the session branch with
   that committer (`git rebase -f`) before `merge --no-ff`.
7. **Process lessons:** worktrees start from old `main`: subagents must `git merge claude/serene-euler-ax5wpx` first.
   The auto-mode classifier fails transiently: retry once. Usage limits stop subagents: resume them with SendMessage.

## Standup log
_(newest first: done · next · blocked)_
- 2026-12-03 (sprint 9): MPU-3, IMU-1, APP5-1 done; testers and reviewer resumed after a usage-limit stop and finished. Open: MPU-3T note that a failed overflow-path FIFO reset sets no resync (accel path too, pre-existing); MODE5-R N6 (no UART drop marker). Next: Hadi bench-tests mode 5 (TODO T-4).
- 2026-12-02 (c): **Done:** bench showed garbled samples after an I2C glitch (FIFO misaligned by a part-read). MPU-2: the driver resets the FIFO after a failed burst (Hadi's decision, C1.6 extended); MPU-2T updated the driver suite (226409 checks PASS, 11/11 mutants). MPLAB project restored twice after the IDE re-saved a stale file list. **Next:** Hadi re-tests on the bench; if glitches are frequent, check SDA/SCL wiring, ground, LED power. **Blocked:** none.
- 2026-12-02 (b): **Done:** GLUE-1T merged (244 checks PASS on the real code). review-mpu: MPU-1R approve, TAP-1R approve, GLUE-1R approve with fixes; fixes applied (watchdog start time, HAL header, tap.h range checks, mock, AI_USAGE rows) and every host suite + XC16 (APP_MODE 0/2/3/4, record.hex) re-run clean. Tester worktrees removed. **Next:** Hadi: Q8 (tap reset after gaps), Q9 (watchdog in modes 0/4), bench T-4. **Blocked:** sim16 (Linux + avr-gcc).
- 2026-12-02 (a): **Done:** Sprint 8 code (MPU-1, TAP-1, GLUE-1 core, `4f229c9`). TAP-1T merged (`93e216c`) and MPU-1T merged; the main agent ran both suites against the real code (host): PASS. XC16 v2.10 builds `record.hex` and compiles `main.c` with -Wall -Wextra, 0 warnings (run outside the sandbox; the license check hangs inside it). Schematic: U2 LIS3DH replaced by J5 8-pin SEN0142 header; netlist diff checked with kicad-cli (only the intended nets changed; ERC findings are the same kinds as before). MPLAB project lists swapped. **Next:** GLUE-1T report, review-mpu (MPU-1R/TAP-1R/GLUE-1R), fix findings, commit main.c. **Blocked:** sim16 halves need Linux + avr-gcc; SEN0142 pin order and pull-ups need the bench (TODO T-4).
- 2026-11-16 (b): **Done:** T-trig, T-c2tx, W2-4, W2-5, 3.7, HAL + all their reviews (MERGE AFTER FIXES each); 10 suites PASS. Usage limit stopped 5 agents at ~12:00 UTC; resumed after reset. **Next:** fix rounds W2-4F/TF, W2-5F2/TF2, 3.7T, W2-6/T, then reviews 3.7R, W2-6R, then the sprint PR. **Blocked:** XC16 build + flash (Hadi's Mac).
- 2026-11-16 (a): Hadi offline: open questions become working assumptions; Sprint 6 (training pipeline) started with 7 agents.
- 2026-11-15 (aa): **SPRINTS 3-4 CLOSED.** PR #2 merged (`c82ad0a`) after PR-3R and a clean run. Remaining work needs Hadi (Q1-Q8) or the Mac (G3, HAL, WS2812 asm). Report draft and citations are ready for the team to edit.
- 2026-11-15 (z): **Done:** S4-1 citations, S4-2 report draft (main wrote it after a harness rule blocked the subagent), S4-3 review + fixes. **Next:** SW-3 citation sweep, then the sprint 3-4 PR to `main`. **Waiting for Hadi:** Q1-Q8.
- 2026-11-15 (y): **Done:** S3-1 (merged); API_glue.md corrected; Q8 added. **Sprint 3 stopping point; Sprint 4 started** (citations, report draft, S3-1 review). **Waiting for Hadi:** Q1-Q8.
- 2026-11-15 (x): **SPRINT 2 CLOSED.** PR #1 merged after PR-2R2 = MERGE and a clean run at `fadde74`. **Sprint 3 started:** S3-1 integration spike. **Waiting for Hadi:** Q1-Q7.
- 2026-11-15 (w): **Done:** 3.8F, WP1-bF2/bT3, SW-2a/b; all 8 suites PASS. **Next:** delta review PR-2R2, then merge PR #1. **Waiting for Hadi:** Q1-Q7.
- 2026-11-15 (v): Hadi signed off ("continue running, don't ask questions, leave notes in the chat"). The API spend limit stopped 3.8F mid-task; resumed after reset. PR #1 opened; pre-merge review running.
- 2026-11-15 (u): **Done:** all fix rounds except 3.8F; 8 suites PASS; e2e soak (3 extra seeds × 4 models) PASS; proxy RAM 2512 B vs C7 2500 B; glue design note for 3.7. **Next:** PR-2 (session branch → main) with a full-diff review. **Waiting for Hadi:** Q1-Q6.
- 2026-11-15 (t): **Done:** WP1-bF + bT2 (lis3dh stall fixed, rulings asserted), WP1-aR, WP4-aR, W2-2R; 8 suites PASS. **Next:** 5 fix rounds running (3.8F, W2-2F, WP4-aF, WP1-aF, WP1-aT2), then the sprint PR to `main`. **Waiting for Hadi:** Q1-Q6.
- 2026-11-15 (s): **Done:** WP1-a + T (merged), WP1-b + T (merged), W2-2 (merged); 7 suites PASS. **Next:** WP1-bF/WP1-bT2, 3.8F, reviews WP1-aR, WP4-aR, W2-2R running. **Waiting for Hadi:** Q1-Q5. **Then:** sprint-boundary PR to `main` with a full-diff review.
- 2026-11-14 (r): **Done:** S2-2F, W2-1F, 3.5F, 3.8R, WP4-a + T (6 suites PASS), WP1-a and WP1-b code. **Next:** WP1-aT, WP1-bT, 3.8F, W2-2, WP4-aR running. **Waiting for Hadi:** Q1-Q5 in open_questions.md. **Blocked:** G3, S2-0b (Mac).
- 2026-11-14 (q): **Done:** 3.3R, 3.4R, 3.5/3.6 (+T, R), W2-1 (+R), S2-2 (+R), 3.8 → **gate G2 met on host and sim16**; 5 suites PASS. Two container restarts survived (work was committed). **Next:** S2-2F, W2-1F, 3.5F, 3.8R running. **Waiting for Hadi:** Q1 (C2), then Q2 (trigger). **Blocked:** S2-0b, G3 (Mac/hardware).
- 2026-11-14 (p): **Done:** S1-7 (Hadi accepted everything; CONTRACTS.md, PLAN adopted, repo layout), S2-0R, S2-1 + S2-1R, sim16 harness, 3.3 + 3.3T (suite PASS on host and sim16, nothing skipped). **Next:** 3.3R, 3.4T, 3.5/3.6 (+T), W2-1, S2-1F all running. **Blocked:** S2-0b (Mac). C2 waits for its fix round, then Hadi.
- 2026-11-14 (o), **SPRINT 2 START (cloud session)**. **Done:** host suites rerun (all PASS), sheet checked by main agent, Hadi's push/PR/merge and git-name decisions recorded. **Next:** review-6 (S2-0R) and research-uart (S2-1) running; decision round S1-7 once S2-0R reports. **Blocked:** S2-0b `make selftest` needs Hadi's Mac (no XC16/MDB here).
- 2026-11-14 (n), **SPRINT 1 STOPPING POINT / HANDOFF**
  - **Done:** S1-1 to S1-5 and S1-8 are merged on main. S1-6 was scrapped.
  - **Next session:**
    1. Check DECISION_SHEET.md against the proposals. The sheet-writer flagged 8 inconsistencies, now in Part B: B1 pin wording, B2 trigger source, B3 nonneg flag, B7 staging size, B8–B10 have no recommendation, and B11 is API deltas. C3 also quotes ms at 4 MIPS rather than 16.
    2. Rerun `make selftest` in spikes/sim.
    3. Hadi works through the sheet (S1-7). Write the agreed contracts to `docs/agent/CONTRACTS.md`.
    4. Sprint 2: C2 proposal, then 3.3–3.8.
  - **Housekeeping:** about 14 stale `run_sim.*` dirs in `$TMPDIR`. Delete the no-op stub `.claude/hooks/guard_docs.py` once this session ends.
  - **Remote:** not used yet, on Hadi's instruction.
- 2026-11-14 (m): **Done:** S1-5 fix round merged. All 7 proposals are final on main. **Next:** S1-8 decision sheet (sheet-writer), S1-4 fix round (spike-sim). **Then:** the sprint stopping point; Hadi plans a handoff to a cloud session.
- 2026-11-14 (l): **Done:** S1-4R merged. **Next:** the S1-4 and S1-5 fix rounds are running in parallel. When both are merged, a Sonnet agent compiles the decision sheet (S1-7 prep). **Env note:** the zoxide banner from `~/.zshrc` appears in every shell output. It's harmless; setting `_ZO_DOCTOR=0` silences it.
- 2026-11-14 (k): **Done:** S1-5R merged with verdict REQUEST CHANGES. Its reconciliation table covers all 7 proposals. **Next:** the S1-5 fix round, and S1-4R (still running). Then the decision sheet.
- 2026-11-14 (j): **Done:** S1-1 fix round merged. S1-1, S1-2 and S1-3 are complete. **Next:** S1-4R and S1-5R; then the decision sheet (S1-7 prep).
- 2026-11-14 (i): **Done:** S1-2 fixes merged; S1-1R merged (APPROVE WITH NITS). **Next:** S1-1 fix round; S1-4R and S1-5R are still running. After that, the decision sheet. **Note:** review-3's worktree had also started from a stale commit; it fast-forwarded to `main` itself.
- 2026-11-14 (h): **Done:** S1-3 fix round merged (`154a01e`). The demo is now a self-guarding acceptance test: the wrong-sign fold scores 83% and fails the 97% threshold. **Next:** S1-1R, S1-4R, S1-5R and the S1-2 fix round.
- 2026-11-14 (g): **Done:** S1-3R merged, verdict REQUEST CHANGES; research-quant is now fixing in its worktree. **Issue:** review-5's worktree was created from a stale commit (`1150592`), so it was told to read the proposals from the main checkout. **Lesson:** check each worktree's base commit right after the agent starts.
- 2026-11-14 (f): **Done:** S1-6 scrapped on Hadi's decision. S1-1, S1-3 and S1-4 delivered and committed. S1-2T and S1-2R merged, and their worktrees removed. **Next:** S1-2 fix round, reviews S1-1R, S1-3R and S1-4R, and S1-5 delivery. Then a sprint review with Hadi (S1-7 decisions) and the handoff to a cloud session. **Blocked:** none.
- 2026-11-14 (e): **Done:** S1-3 delivered. It confirmed `ug.txt` was its file: a failed `cd` made `pdftotext` write to the project root. The file has been moved out. Added `.claude/worktrees/` to `.gitignore`. Fixed the PLAN 3.6 int16/int8 inconsistency that research-quant flagged. **Next:** review-2 is checking S1-3. **Lesson for future briefs:** tell agents to `cd` with quoted absolute paths and to check that the `cd` succeeded before writing output files.
- 2026-11-14 (d): **Done:** base commit `ea537f2` on master, so worktree mode is on. S1-2 implemented. Main agent's review: the code matches its spec. Open concern: the `>>11` energy scale may be too coarse for small motions. `ug.txt` is gone. **Next:** S1-2T and S1-2R are running in worktrees. Once qa-guard reports, fix the hook's worktree bypass: paths under `.claude/worktrees/<name>/docs/...` are not checked. **Note:** the guard's Bash heuristic blocked the main agent's own commit because the commit message mentioned the archive folder. That is the documented false positive; the workaround is to put the message in a file (`git commit -F`).
- 2026-11-14 (c): **Done:** S1-6 implemented. Main agent read the diff and found one small issue: the shebang, module docstring and `__main__` guard sit outside the AI markers. **Next:** qa-guard is writing independent tests and reviewing it. One test plus review agent was used because the ticket is small. **Issue:** a 985 KB XC16 user-guide text dump (`ug.txt`) appeared in the project root, outside every subagent's allowed paths. research-quant is the likely source; it has been asked to confirm and remove it. Don't commit it.
- 2026-11-14 (b): **Done:** verified the toolchain; XC16 and the MDB simulator are present. Sprint 1 planned. **Next:** six Sonnet subagents start on S1-1 to S1-6. **Blocked:** S1-7 needs their proposals.
- 2026-11-14 (a): **Done:** docs framework, AGENTS.md, TEAM_PROCESS.md, plan draft. Moved the original files to `docs/archive/`. **Next:** S0-3 contracts. **Blocked:** S0-1, the remote, which Hadi is adding.
