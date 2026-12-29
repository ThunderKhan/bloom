# T026 — Independent synthetic source for F1 and F2

| Field | Value |
| --- | --- |
| ID / Type / Priority | T026 / Verification fixture / P0 |
| Status | DONE |
| Owner / reviewer | Fixture builder / Independent fixture reviewer |
| Branch / worktree | ticket/T026 / ../bloom-T026 |
| Parallel wave | A |
| Prerequisites | None. Uses the published stimulus description only. |
| Requirement | [NFR-026](../REQUIREMENTS.md) |
| Spec references | [F1](../contract.md#time), [F2](../contract.md#frame-plan) |

## Goal and functional scope

Produce reproducible raw screen, camera and audio inputs with detectable pause leakage. No capture, clock logic, playback or frozen application interface.

## Independence and technical requirements

Own `proof/fixture/` and its isolated fixture workflow. Emit bytes in Blood, inspect with a separate standard-library verifier, use no devices or downloaded samples. The source is independent of device or ABI feasibility. Keep the T001 gate intact.

## Acceptance criteria

- [x] Identical consecutive runs, 270 wall ticks and 432,000 PCM samples, including explicit paused content and aligned flash and tone.
- [x] Damaged video, camera, paused audio, tone, tail and truncated records fail specific checks.
- [x] Native Windows and Linux runs pass without retaining test media.

## Verification plan

Use the [commands and independent tick table](../../proof/fixture/README.md). Compare all bytes, including the tone crossing frame boundaries. Recheck 30 Hz and 48 kHz hand totals. Never treat fixture generation as a passing product test.

## Definition of done

Both native checks, corruption controls and independent review pass. Record integration in the ledger or PR. Keep physical results separate.

## Handoff

Baseline 52f9a70. Linux Blood 0.0.26 check and lint passed, with Zig 0.14.1 Clang backend and GCC link for this environment. The verifier passed repeatability and six negative controls. [Windows Server 2025 x64](https://github.com/ThunderKhan/bloom/actions/runs/52455024377) at 7bd4d17 passed check, lint, native build, every sample and all six negative checks. Independent fixture review PASS on the same source tree. Hand totals and marker positions at active tick 90 and trimmed tick 60 verified independently. Integration via [PR #5](https://github.com/ThunderKhan/bloom/pull/5). Future integration uses this source after the hardware gate.
