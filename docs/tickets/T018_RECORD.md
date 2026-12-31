# T018 — Compose the recording path

| Field | Value |
| --- | --- |
| ID | T018 |
| Type / priority | Integration / P0 |
| Status | BLOCKED |
| Owner / reviewer | Recorder builder / Independent reviewer |
| Branch / worktree | ticket/T018 / GitHub branch |
| Parallel wave | D |
| Prerequisites | Independent PASS and integration of [T003](T003_CLOCK.md), [T004](T004_SESSION.md), [T005](T005_DISPLAY.md), [T006](T006_CAMERA.md), [T007](T007_AUDIO.md), [T008](T008_GROUPS.md), [T010](T010_START.md), [T011](T011_LIVE.md), [T012](T012_FOCUS.md) |
| Requirement | [FR-018](../REQUIREMENTS.md) |
| Spec references | [04_TRD](../04_TRD.md#local-backend), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

A real offline desktop session must produce an editable synchronized take.

## Independence and technical requirements

Own `host/record/`, this ticket and matching checks under `tests/T018/` if needed. Use actual prerequisite modules. Substitute v1 fixtures only for interfaces outside this integration boundary. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Wire start and live surfaces to native inputs, time mapper, session, focus and group writers. Enforce queue policy, teardown and restoration of controls.

## Acceptance criteria

- [ ] Complete the owner-deferred [attended Windows 11 trial](../../proof/media/README.md#attended-device-probe-only) on a named consented hardware baseline. Preserve a sanitized receipt with physical timing, verify clock calibration and all six peak offsets ≤80 ms. Reject missing or invalid pulses, failed recovery or loss. Require independent review before closing T018.

- [ ] A physical six-minute take includes every scene, one pause and confirmed independent sources.
- [ ] Device loss, lock or sustained overload stops all capture and preserves sealed duration.

## Verification plan

Decode raw fixtures and real tracks. Inspect scene log against a known schedule, pixel exclusion, counters and device release.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline c2e9e89, code candidate 86f7560, [draft #26](https://github.com/ThunderKhan/bloom/pull/26).
- [Windows synthetic run](https://github.com/ThunderKhan/bloom/actions/runs/52682430004) passed. See the [trial guide](../../host/record/README.md) for reproduction and expected outputs.
- Follow-up 6004aff protects the next due frame using the existing repeat slot. Independent simulation passed 32,400 selections at 20 and 42 ms lag across resume offsets and group boundaries. All 36 sustained 90 ms cases triggered overload. This is scheduling evidence only.
- Overall verdict INCONCLUSIVE pending attended timing, six-minute take, loss tests and independent acceptance. No integration yet.
