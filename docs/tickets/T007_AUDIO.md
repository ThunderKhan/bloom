# T007 — Independent endpoint capture

| Field | Value |
| --- | --- |
| ID | T007 |
| Type / priority | Local engine slice / P0 |
| Status | IN_REVIEW |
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

- [ ] Distinct left and right tones survive the four enable combinations on the expected tracks.
- [ ] Revocation and overflow stop explicitly. No stream starts for an unchecked endpoint.

## Verification plan

Run isolated impulse inputs, a drift trace and a real loopback take. Compare sample counts and channel identity to the tone schedule.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Base 10c4e69956e72db4dcd665de4c71a5fc92586874. Candidate, Windows results and review tracked in the ticket/T007 PR.
- See [audio checks](../../windows/audio/README.md) and delegated audio.yml. Synthetic inputs only.
- Independent verdict and integration pending. Physical loopback and drift verification deferred to T018.
