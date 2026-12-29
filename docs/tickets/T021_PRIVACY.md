# T021 — Independent privacy audit

| Field | Value |
| --- | --- |
| ID | T021 |
| Type / priority | Verification / P0 |
| Status | DRAFT |
| Owner / reviewer | Unassigned / Unassigned |
| Branch / worktree | ticket/T021 / ../bloom-T021 (planned) |
| Parallel wave | F |
| Prerequisites | Independent PASS and integration of [T020](T020_STUDIO.md) |
| Requirement | [NFR-021](../REQUIREMENTS.md) |
| Spec references | [SECURITY](../SECURITY.md#trust-and-consent), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

Every persisted or transmitted field must be explained by consent and delivery rules.

## Independence and technical requirements

Own `evidence/privacy/`, this ticket and matching checks under `tests/T021/` if needed. Audit an immutable integrated build. Return failures to module owners. Do not modify the implementation under review. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Review actual artifact inventory, connection attempts, device use, path containment and metadata. Log sanitized findings and route corrections to owners.

## Acceptance criteria

- [ ] Offline A and C pass with expected tracks only and zero application network attempts.
- [ ] Disallowed linked destinations, hidden streams, unauthorized clicks or sensitive diagnostics fail the gate.

## Verification plan

Monitor process and file activity, inspect decoded streams, repeat permission denial and local-only project handling on the integrated build.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline, candidate commit and changed paths — pending
- Commands, inputs, expected and observed results — pending
- Reviewer and verdict (PASS / FAIL / INCONCLUSIVE) — pending
- Risks, blockers and next action — pending assignment
- Integrated revision and evidence link — pending
