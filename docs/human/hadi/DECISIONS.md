# Hadi: explicit statements and decisions

This file is append-only. See AGENTS.md §4.

## 2026-11-14: Docs governance structure
- Statement: "docs/human/{person} should only be updated when someone makes a statement or decision explicitly. prompt the user if its unclear whether their decision or statement is explicit."
- Context: Setting up the docs framework.
- Supersedes: none

## 2026-11-14: Agent folders are free to edit
- Statement: "docs/agent/{person} can be updated by you whenever."
- Context: Setting up the docs framework.
- Supersedes: none

## 2026-11-14: Agents stay in their own person's folders
- Statement: "agents can only interact with their own {person}'s folders."
- Context: Setting up the docs framework. It isn't settled yet whether "interact" includes *reading* other people's folders.
- Supersedes: none

## 2026-11-14: Shared top-level docs need consensus
- Statement: "within docs/human/ and docs/agent/ there may be files outside of a subdirectory. These shuoldn't be edited until we give clear consesus." … "files like docs/human/TRAINING_PIPELINE.md where multiple people have come to a consesus or one person has made a clear decision that isnt contested by anyone else. the same goes for docs/agent/*.md"
- Context: Setting up the docs framework.
- Supersedes: none

## 2026-11-14: Use cheaper subagents with unambiguous briefs
- Statement: "You should use subagents of cheaper models, like Sonnet 5.5 Medium, and give them clear unambigious instructions."
- Context: How the project work will be carried out.
- Supersedes: none

## 2026-11-14: Reading is allowed everywhere
- Statement: "Reading is allowed anywhere within the repo."
- Context: Answers whether "interact" includes reading.
- Supersedes: clarifies "Agents stay in their own person's folders" (that rule is about writing only)

## 2026-11-14: Shared ownership
- Statement: "Everyone owns everything, nothing is split."
- Context: Resolves the conflict between proposal.pdf (one lead per part) and INITIAL_OVERVIEW.md ("EVERYONE").
- Supersedes: none

## 2026-11-14: Agents may edit any code; git records who
- Statement: "Yes, its okay because it will show exactly who's agent made a change in git commit logs"
- Context: Answers whether an agent may edit code in modules other people work on.
- Supersedes: none

## 2026-11-14: The AI usage log only separates agent from human
- Statement: "for the log differentiation only matters between agent and human. not between different agents and different humans. We can differentiate later from git diff for different agents/humans"
- Context: How AI_USAGE.md is kept.
- Supersedes: none

## 2026-11-14: Subagents are managed like employees, SCRUM style
- Statement: "you should be keeping track of your subagents and reviewing their work, and asking other subagents to cross check their work / write tests. They aren't contractors, they are employees. Keep track of them SCRUM style"
- Context: How subagents are run.
- Supersedes: none

## 2026-11-14: Rule for top-level docs and conflicts
- Statement: "if a human makes an explicit decision that isnt contested by top-level documents, then you can directly place it in the top-level. the issue arises when a statement/decision conflicts with the top-level, in which case the human can overrule it as a trivial conflict, or decide to speak with the others and compromise with them. just make it clear to the human when something they are saying is conflicting a top level statement"
- Context: Replaces the earlier "consensus first" rule for top-level files.
- Supersedes: "Shared top-level docs need consensus" (2026-11-14)

## 2026-11-14: Subagents work in git worktrees
- Statement: "Use worktree mode please."
- Context: Each subagent works on its own git worktree and branch instead of the shared checkout.
- Supersedes: none

## 2026-11-14: Base commit for worktrees
- Statement: chose "Commit stable files (Recommended)": commit AGENTS.md, CLAUDE.md, docs/human, the plan, board and review, .gitignore, the hook, and the archive move on master. Leave out the in-progress proposals, spikes and ug.txt.
- Context: Answer to a direct question about the worktree base commit.
- Supersedes: none

## 2026-11-14: The main agent merges subagent branches after review
- Statement: chose "I merge after review (Recommended)": the main agent merges locally once a ticket is done, meaning the tests it ran itself pass and the review findings are fixed. Visible on the board and in git log.
- Context: Answer to a direct question about who merges worktree branches.
- Supersedes: none

## 2026-11-14: Scrap the docs write-guard
- Statement: "Fully scrap qa-guard. We have git commit history for a reason. I'll setup the remote in just a second. continue without worrying about stuff like that"
- Context: The PreToolUse write-guard hook and its test suite were removed. Accountability comes from git history, not from enforcement tooling.
- Supersedes: none

## 2026-11-14: Agents may push, open PRs and merge PRs
- Statement: "You may push to remote as you will, and open PR's as you will. As the orchestrator, you may even merge PR's as you will. But, i recommend and urge you to take precautionary measures before merging."
- Context: Cloud session. The earlier "don't push" note dated from before the remote existed. Hadi expects Sonnet subagent reviews before any merge.
- Supersedes: none (replaces the informal "agents do not push or fetch until told to" note in BOARD.md)

## 2026-11-14: Distinct git name for agent commits
- Statement: "Please use a distinct name for your git identity. id say hadi ahmad claude or something"
- Context: Agent commits now use the name `Hadi Ahmad (Claude)` with Hadi's email, plus the Co-Authored-By trailer (AGENTS.md §7 still holds: it is Hadi's identity). Commit 1 of this session went out under plain "Hadi Ahmad"; it was left as is, not rewritten.
- Supersedes: none

## 2026-11-14: Contracts C1, C3-C7: accept every Part A recommendation
- Statement: "Accept every recommendation in DECISION_SHEET.md Part A (46 items, C1-D1 through C7-D6) as written." (answered "Yes, accept all")
- Context: S1-7 decision round. The contract text comes from each proposal's own recommendation (the sheet is a summary). FYI conflicts with INITIAL_OVERVIEW (footnotes 1-7 of the sheet) were shown in the question. The bulb method (C6b D5) was not part of Part A and stays open.
- Supersedes: none

## 2026-11-14: Cross-contract choices B1-B11
- Statement: "Accept the Part B recommendations in docs/agent/hadi/S1-7_DECISION_ROUND.md (B1-B11) as written." (answered "Yes, accept B1-B11")
- Context: S1-7 decision round. Includes pin layout (a) provisional on the lab-board check, software trigger with the rule in follow-up S2-2, isqrt energy, 96 B staging, 100 Hz/±4 g lock for v1, interrupt priorities, tap-in-window ignored, `int8_t gesture_init`.
- Supersedes: none

## 2026-11-14: Repository layout
- Statement: "Product code lives in firmware/src/ (one .c/.h pair per module), host tests in firmware/test/, Python tools in tools/ (features_ref, infer_ref, export_model, recorder); spikes stay in docs/agent/hadi/spikes/." (answered "Yes")
- Context: PLAN WP5 had only proposed it.
- Supersedes: none

## 2026-11-14: Adopt the plan
- Statement: "Adopt docs/agent/hadi/PLAN.md as the team plan; it moves to docs/agent/PLAN.md." (answered "Yes, adopt it")
- Context: Sprint 2 follows its tickets 3.3-3.8.
- Supersedes: none

## 2026-11-16: Open questions are not accepted, but development may proceed on them
- Statement: "I haven't explicitly accepted any of the questions in open_questions. But you can continue with thei rdevelopment anyway. Place that top-level decision in docs/agent/"
- Context: Hadi going offline. Q1-Q8 in docs/agent/hadi/open_questions.md stay open; the agent recommendations become working assumptions for development (recorded top-level in docs/agent/WORKING_ASSUMPTIONS.md).
- Supersedes: none (replaces the agent's own handoff rule "do not code gesture.c, the trigger module or the C2 TX pump before Q1/Q2 are answered", which was an agent note, not a decision)

## 2026-11-16: Prioritise the training pipeline
- Statement: "Continue without me, prioritize the training pipeline. I want to be able to start training in the near future."
- Context: Hadi offline; the agent works without asking questions.
- Supersedes: none

## 2026-11-18: LIS3DH breakout has no INT2; overrule C6.1
- Statement: "my LIS3DH only has Vin 3Vo GND SCL SDA SDO CS INT A1 A2 A3" / "option 1: overrule. note it in some todo place, we can do big fixes later."
- Context: Adafruit LIS3DH breakout exposes only INT (= INT1). CONTRACTS.md C6.1 routed the click to INT2 → RB12. The click path is now a working assumption (poll CLICK_SRC on each FIFO drain); firmware fix deferred to docs/agent/hadi/TODO.md.
- Supersedes: none (overrules the CONTRACTS.md C6.1 INT2 line of 2026-11-14)

## 2026-12-02: Swap the LIS3DH for an MPU6050, fully (overrule C0)
- Statement: "Make the swap. fully" (answered "Overrule" to the conflict with CONTRACTS.md C0/C1.4/C1.6/C5/C6.1)
- Context: replace the LIS3DH with an MPU6050 everywhere: driver, HAL, tests, contracts, schematic. Overrules the LIS3DH lines of CONTRACTS.md C0 (2026-11-14) and C6.1 (2026-11-18).
- Supersedes: none (overrules "LIS3DH at 100 Hz ODR, ±4 g, high-resolution (12-bit)", CONTRACTS.md C0, 2026-11-14)

## 2026-12-02: Double tap comes from a software detector
- Statement: "Software detector" (answered to: "The MPU6050 has no hardware double-tap (no click engine). What should happen to double-tap (mode 3 re-zero, GESTURE_EVT_DOUBLE_TAP)?" with option "New tap.c/.h module that finds two sharp spikes within a time window in the drained samples")
- Context: the MPU6050 has no click engine; GESTURE_EVT_DOUBLE_TAP and the mode 3 re-zero now come from firmware/src/tap.c.
- Supersedes: none (replaces the LIS3DH CLICK_SRC path of CONTRACTS.md C5 Events and C6.1)

## 2026-12-02: The MPU6050 board is the DFRobot SEN0142
- Statement: "SEN0142" (answered to: "Which MPU6050 board do you have?")
- Context: pin order and AD0 default are not stated on the DFRobot wiki; the schematic pinout must be checked against the board's silkscreen. Firmware probes 0x68 and 0x69.
- Supersedes: none

## 2026-12-02: Reset the MPU6050 FIFO after a failed FIFO read
- Statement: "Yes, add the fix" (answered to: "if a FIFO read fails partway, reset the FIFO, like the overflow path already does. Should I make that change?")
- Context: on the bench the level display went haywire after a glitch; a part-read left the FIFO misaligned and every later sample was garbage.
- Supersedes: none (extends CONTRACTS.md C1.6)

## 2026-12-02: LED matrix powered from 3.3 V
- Statement: "i just attached it to 3.3V instead"
- Context: with 5 V power and 3.3 V data the matrix froze and showed noise; this replaces the level shifter in CONTRACTS.md C6. Conflict raised; Hadi chose "Overrule".
- Supersedes: CONTRACTS.md C6 Hardware (74AHCT125 level shifter, 5 V supply)

## 2026-12-02: Test mode 5 uses the gyroscope
- Statement: "can you start using the gyroscope data as well? ... you can put it in a different test mode 5 and make it visually intuitive. the led doesnt have to output raw data, it can be derived data ... (like subtracting gravity by using the gyroscope)"
- Context: the design of the derived display was left to the agent ("idk exactly how that would work").
- Supersedes: none (C0 keeps the gyro in standby for modes 0-4)

## 2026-12-02: Test mode 5 streams all six axes over Bluetooth
- Statement: "also the test mdoe 5 should also use bluetooth with all 6 axises."
- Context: mode 5 UART1 / HC-06 output.
- Supersedes: none

## 2026-12-08: Gyro in the gesture pipeline, gravity-aligned frame (overrule C0)
- Statement: "continue. but after the proposal just continue fully. dont wait for the team. im superseding the decision"
- Context: adopts proposal `docs/agent/hadi/proposals/C8_gravity_frame.md` (C8-D1 yes): gyro on in modes 0 and 4, windows re-expressed in an up / forward / left frame fixed at the trigger, heading ignored. Earlier the same day: "i want gestures to be agnostic to the xy plane (ground plane) without necessarily being agnostic to the yz or xz planes" and "a circle on the xy plane should be different from a circle on the xz plane". Options C8-D2..D4 were not chosen by Hadi; the agent's recommendations are working assumptions.
- Supersedes: none (overrules "gyro in standby" of CONTRACTS.md C0, 2026-12-02)

## 2026-12-08: App modes reduced to RUN, RECORD, FRAME VIEW
- Statement: "can you change the app_modes so they are more relevant. we dont need to test things separately anymore since everything is working"
- Context: firmware/app/main.c modes are now 0 RUN, 1 RECORD (was 4), 2 FRAME VIEW (live view of the C8 frame, new). LED test, raw accel, level and 6-axis modes (1, 2, 3, 5) removed. Mode list chosen by the agent.
- Supersedes: "Test mode 5 uses the gyroscope" and "Test mode 5 streams all six axes over Bluetooth" (2026-12-02)

## 2026-12-10: Twist gate instead of a 4th gyro axis
- Statement: "Twist gate" (answered to: "the twist gate (no re-recording), or the full 4th gyro axis (re-record everything)?")
- Context: noise windows showed up as twist on the bench. The firmware now accepts twist only with >= 40 deg of roll about the tip during the window (CONTRACTS C8); the model and recordings are unchanged.
- Supersedes: none

## 2026-12-10: Icon blanks after 2 s, DISPLAY_CAP halved
- Statement: "lets blank the icon after 2 seconds and halve display_cap"
- Context: battery life and LED supply dips on 2 AA cells. DISPLAY_CAP 32 -> 16; RUN/RECORD blank the matrix 2 s after an icon.
- Supersedes: none

## 2026-12-10: Gyro tip-rate axis in the window, replacing the twist gate
- Statement: "i want to keep training. and actually fix the twist issue. this gated workaround is buns"
- Context: replaces the twist gate with the option offered the same day: a 4th window axis W (gyro rate about the tip) as a model input. All recordings must be redone (CONTRACTS C1.3 note, C8).
- Supersedes: 2026-12-10 "Twist gate instead of a 4th gyro axis"

## 2026-12-15: WS2812 data moved to RB6, open-drain
- Statement: "Move it to RB6" (then "Overrule" for CONTRACTS C6.1/C6.3)
- Context: 3.3 V data from RB15 did not clear the 5 V matrix's VIH. Data now on RB6 (pin 15, 5 V tolerant), open-drain with a 1 kOhm pull-up to the matrix 5 V; firmware changed in ws2812_send.s and ws2812_pic24.c.
- Supersedes: 2026-12-02 matrix on the 3.3 V rail with data straight from RB15 (CONTRACTS C6.3)

## 2026-12-15: WS2812 data on RB5 (pin 14) instead of RB6
- Statement: "wait can we do another pin? pin 14"
- Context: same open-drain wiring (1 kOhm pull-up to the matrix 5 V), on RB5 (pin 14, 5 V tolerant, PGED3/ASDA1 unused). CONTRACTS C6.1/C6.3 updated in place; the RB6 text was never committed.
- Supersedes: 2026-12-15 "WS2812 data moved to RB6, open-drain"

## 2026-12-15: DISPLAY_CAP back to 32
- Statement: "Yes, set cap to 32"
- Context: the matrix's "red tint" was the salmon (THRUST) and magenta (CIRCLE_CCW) icons, which are meant to look pink; after a bench test at 64, cap set to 32. Matches CONTRACTS C6.3.
- Supersedes: 2026-12-10 "Icon blanks after 2 s, DISPLAY_CAP halved" (cap part only; the 2 s blank stays)
