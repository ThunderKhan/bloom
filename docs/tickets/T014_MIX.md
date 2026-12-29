# T014 — Review audio mix

| Field | Value |
| --- | --- |
| ID | T014 |
| Type / priority | Local engine slice / P0 |
| Status | DRAFT |
| Owner / reviewer | Unassigned / Unassigned |
| Branch / worktree | ticket/T014 / ../bloom-T014 (planned) |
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

- Baseline, candidate commit and changed paths — pending
- Commands, inputs, expected and observed results — pending
- Reviewer and verdict (PASS / FAIL / INCONCLUSIVE) — pending
- Risks, blockers and next action — pending assignment
- Integrated revision and evidence link — pending
