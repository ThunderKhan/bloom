# T014 — Review audio mix

| Field | Value |
| --- | --- |
| ID | T014 |
| Type / priority | Local engine slice / P0 |
| Status | DONE |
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

- [x] A 0.25 mono signal at gain 2 yields 0.5 on both channels.
- [x] Overload saturates with warning. All muted yields no output track.

## Verification plan

Use signed sample pairs, silence and impulse at trimOut. Compare channel values, output length and clipping flags.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

Independent PASS on e84f05adf227e4074c4f9edd9e35bf09813d1112 from baseline 26a8118. Integrated via [PR #16](https://github.com/ThunderKhan/bloom/pull/16) f71f65a. [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52546217675) and shared gates passed. Five tests per Blood engine cover global sample windows, mute, gain, stereo order, clipping and invalid inputs. T019 must consume these windows in preview and delivery.

Run [core checks](../../shared/README.md) in core/mix. Supply signed PCM16 divided by 32768. Skip audio when emit is false. Otherwise require matching frames throughout the half-open window and accumulate clipping warnings.
