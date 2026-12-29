# T007 — Independent endpoint capture

| Field | Value |
| --- | --- |
| ID | T007 |
| Type / priority | Local engine slice / P0 |
| Status | DONE |
| Owner / reviewer | Audio builder / Audio reviewer |
| Branch / worktree | ticket/T007 / GitHub branch |
| Parallel wave | C |
| Prerequisites | Independent PASS and integration of [T002](T002_CONTRACT.md) |
| Requirement | [FR-007](../REQUIREMENTS.md) |
| Spec references | [04_TRD](../04_TRD.md#local-backend), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

Microphone and playback mix must be separately selectable and synchronized.

## Independence and technical requirements

Own `windows/audio/`, this ticket and matching checks under `tests/T007/` if needed. Use frozen v1 data and contract doubles for peer modules. No peer implementation or shared wiring edits. Demonstrate this boundary in isolation. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Open shared-mode endpoints independently. Map device positions, resample to 48 kHz using contract ratios and expose discontinuity and overflow faults.

## Acceptance criteria

- [x] Distinct left and right tones survive the four enable combinations on the expected tracks.
- [x] Revocation and overflow stop explicitly. No stream starts for an unchecked endpoint.

## Verification plan

Run isolated impulse inputs, a drift trace and a real loopback take. Compare sample counts and channel identity to the tone schedule.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

Independent PASS on b01915f72885deea3a7af5cac7c495c0558dd674 from baseline 10c4e69. Integrated via [PR #14](https://github.com/ThunderKhan/bloom/pull/14) c5b4aba. [Synthetic audio checks](https://github.com/ThunderKhan/bloom/actions/runs/52544785325) and shared gates passed. See [worker notes](../../windows/audio/README.md).

Synthetic F1 yielded 288000 frames per enabled track across all four combinations. The drift trace yielded 480048 frames. Permission, position, timestamp, overload and loss checks passed. T018 must verify live loopback, latency, resampling quality and driver behavior.
