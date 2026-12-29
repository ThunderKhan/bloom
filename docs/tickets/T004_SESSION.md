# T004 — Session state transitions

| Field | Value |
| --- | --- |
| ID | T004 |
| Type / priority | Local engine slice / P0 |
| Status | IN_REVIEW |
| Owner / reviewer | Session builder / Session reviewer |
| Branch / worktree | ticket/T004 / isolated GitHub branch |
| Parallel wave | C |
| Prerequisites | Independent PASS and integration of [T002](T002_CONTRACT.md) |
| Requirement | [FR-004](../REQUIREMENTS.md) |
| Spec references | [contract](../contract.md#commands), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

A single coordinator must accept only valid lifecycle operations and serialize shutdown.

## Independence and technical requirements

Own `core/session/`, this ticket and matching checks under `tests/T004/` if needed. Use frozen v1 data and contract doubles for peer modules. No peer implementation or shared wiring edits. Demonstrate this boundary in isolation. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Implement acknowledged actions, per-take flags, rollback, stale-generation filtering and stop on loss against fake devices.

## Acceptance criteria

- [ ] Pause seals once, resume rechecks sources and Stop drains exactly once.
- [ ] Duplicate Stop, denied arming, lock and late frames cannot restart capture or leave an open source.

## Verification plan

Walk every command row with a fake device log and verify negative transitions leave committed data unchanged.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline 1c3603e5b00a401b2dd2bde1389aabe9dfdfa2b3. See the ticket PR for candidate SHA, CI and review.
- Changed paths are this ticket and core/session. Run python shared/check.py from the root, then blood check, blood lint, blood test --engine vm and blood test --engine native from core/session.
- Synthetic host doubles count opens, rollbacks, seals and drains. Expect one pause seal, two start checks and one shared stop drain for F1. Expect stale and invalid commands to preserve state.
- Tests cover the session boundary only. Host IDs stand in for device and folder validation. Project time, event coordinates, edit history, storage and export work belong to peers. No device, file or media operations are performed.
- Next action is independent review after both test engines pass. Integration pending.
