# T017 — Open or salvage a project

| Field | Value |
| --- | --- |
| ID | T017 |
| Type / priority | Local engine slice / P0 |
| Status | DONE |
| Owner / reviewer | Recovery builder / Pending |
| Branch / worktree | ticket/T017 / ../bloom-T017 |
| Parallel wave | C |
| Prerequisites | Independent PASS and integration of [T002](T002_CONTRACT.md) |
| Requirement | [NFR-017](../REQUIREMENTS.md) |
| Spec references | [STORAGE](../STORAGE.md#recovery-and-lifecycle), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

Users must reopen a valid take or salvage only the contiguous verified prefix.

## Independence and technical requirements

Own `store/recover/`, this ticket and matching checks under `tests/T017/` if needed. Use frozen v1 data and contract doubles for peer modules. No peer implementation or shared wiring edits. Demonstrate this boundary in isolation. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Read a bounded journal, validate handles, versions and media, offer backup revision or copy a confirmed recovery with new identity.

## Acceptance criteria

- [x] A kill at 13 s with two sealed groups offers exactly 10 s and reopens a separate copy.
- [x] Missing first group, unsafe path, excessive row or unknown version cannot trigger a rewrite.

## Verification plan

Mutate one fixture field at a time, truncate rows, substitute a missing group and compare source hashes and offered duration.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline c2e9e89, candidate 71121bd867c51cbfb38130403d0a37555b511ef5, changed paths in [PR #28](https://github.com/ThunderKhan/bloom/pull/28).
- Commands and results in [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52681992912). A simulated interrupted recording recovered the verified ten seconds without source changes. A duration-only media fault preserved five seconds. T020 must attach T009 edit validation and event replay. T022 retains live process termination.
- Independent Recovery reviewer PASS on the candidate above.
- Integrated at 08586d95422f49563998113bd09fbacda624cef7.
