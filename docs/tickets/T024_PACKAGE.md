# T024 — Portable offline distribution

| Field | Value |
| --- | --- |
| ID | T024 |
| Type / priority | Packaging / P0 |
| Status | DRAFT |
| Owner / reviewer | Unassigned / Unassigned |
| Branch / worktree | ticket/T024 / ../bloom-T024 (planned) |
| Parallel wave | G |
| Prerequisites | Independent PASS and integration of [T021](T021_PRIVACY.md), [T022](T022_SOAK.md), [T023](T023_USABILITY.md) |
| Requirement | [NFR-024](../REQUIREMENTS.md) |
| Spec references | [GETTING_STARTED](../GETTING_STARTED.md#end-user), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

A clean Windows user must extract, run, upgrade and remove Bloom offline.

## Independence and technical requirements

Own `release/package/`, this ticket and matching checks under `tests/T024/` if needed. Use the audited integration tree. Own the installation guide update. No remote publication. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Build an inventory-controlled archive, document tested commands, provenance, digest, notices, signature status and known limitations. Own the installation guide update.

## Acceptance criteria

- [ ] A fresh standard user completes A without a compiler, network or elevation and retains projects on uninstall.
- [ ] Missing transforms yield guidance. Unexpected binaries, missing rights or checksum mismatch block distribution.

## Verification plan

Compare archive manifest against allowlist, repeat offline extraction, upgrade and uninstall. Reopen an older v1 copy and check source hashes.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline, candidate commit and changed paths — pending
- Commands, inputs, expected and observed results — pending
- Reviewer and verdict (PASS / FAIL / INCONCLUSIVE) — pending
- Risks, blockers and next action — pending assignment
- Integrated revision and evidence link — pending
