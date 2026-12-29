# T009 — Reversible project edits

| Field | Value |
| --- | --- |
| ID | T009 |
| Type / priority | Local engine slice / P0 |
| Status | IN_REVIEW |
| Owner / reviewer | Edits builder / Edits reviewer |
| Branch / worktree | ticket/T009 / ../bloom-T009 |
| Parallel wave | C |
| Prerequisites | Independent PASS and integration of [T002](T002_CONTRACT.md) |
| Requirement | [FR-009](../REQUIREMENTS.md) |
| Spec references | [STORAGE](../STORAGE.md#write-protocol), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

Changing a scene, trim, motion or gain must preserve the original take.

## Independence and technical requirements

Own `store/edits/`, this ticket and matching checks under `tests/T009/` if needed. Use frozen v1 data and contract doubles for peer modules. No peer implementation or shared wiring edits. Demonstrate this boundary in isolation. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Validate revision, effective cues and bounds. Implement immutable drafts, undo, redo and temp replacement with backup. Load defaults from sealed events only on first edit.

## Acceptance criteria

- [ ] An F2 adjustment persists across restart and undo restores the prior draft.
- [ ] A stale base, overlap, invalid trim or interrupted replacement leaves the previous revision readable.

## Verification plan

Round-trip fixtures, undo then branch history and compare original file hashes before and after failed writes.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline 26a8118. Candidate and check results tracked in the ticket/T009 PR.
- Run `pwsh -NoProfile -File store/edits/windows.ps1` on Windows x64. Expect PASS for synthetic F2 round trip, new history on reopen, undo and branch, malformed edits, locked destination, retry, previous revision and unchanged synthetic source bytes.
- The host supplies the exclusive lock and verified project, ordered effective events and accepted focus suggestions. No device, application wiring, power-loss guarantee or recovery UI. Independent verdict and integration pending.
