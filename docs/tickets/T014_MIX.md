# T014 — Review audio mix

| Field | Value |
| --- | --- |
| ID | T014 |
| Type / priority | Local engine slice / P0 |
| Status | IN_REVIEW |
| Owner / reviewer | Mix builder / Mix reviewer |
| Branch / worktree | ticket/T014 / GitHub branch |
| Parallel wave | C |
| Prerequisites | Independent PASS and integration of [T002](T002_CONTRACT.md) |
| Requirement | [FR-014](../REQUIREMENTS.md) |
| Spec references | [04_TRD](../04_TRD.md#delivery-contract), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

Each enabled audio track must have a reversible gain and mute setting.

## Independence and technical requirements

Own `core/mix/`, this ticket and matching checks under `tests/T014/` if needed. Use frozen v1 data and contract doubles for peer modules. No peer implementation or shared wiring edits. Demonstrate this boundary in isolation. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Apply trim-aligned sample windows, mono duplication, stereo gain, saturation and clipping flag to both playback and delivery.

## Acceptance criteria

- [ ] A 0.25 mono signal at gain 2 yields 0.5 on both channels.
- [ ] Overload saturates with warning. All muted yields no output track.

## Verification plan

Use signed sample pairs, silence and impulse at trimOut. Compare channel values, output length and clipping flags.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline 26a8118. Candidate and independent verdict tracked on ticket/T014.
- Run [core checks](../../shared/README.md) in core/mix. Expect 192000 F2 stereo frames and no sample at trimOut. Tests use normalized amplitudes.
- T019 consumes the same window for review and delivery. Pin a window from the saved settings. Skip audio when emit is false. Otherwise feed each global index in [first, end_exclusive) with matching PCM16 divided by 32768. Treat missing output inside that interval as a fault. Accumulate clipping warnings until revision changes. Gain zero keeps the enabled track silent.
- Integration evidence pending.
