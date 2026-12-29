# Delivery plan

Each row links to a standalone issue. All are P0 within this proposal. Dependencies are the exact integration prerequisites, not every earlier wave. Wave A has two platform proofs and a standalone synthetic stimulus. The stimulus was split out of fixture preparation so it can be verified without devices. A negative result blocks T002. Release work begins only when actual integrated evidence exists.

| Wave | Exit |
| --- | --- |
| A | Windows ABI, synthetic encoding and source fixtures |
| B | Frozen interfaces, fixture pack and build checks |
| C | Independently verifiable recorder, editor and delivery slices |
| D | Real capture with attended Windows 11 evidence and shared render paths |
| E | End-to-end offline studio |
| F | Independent privacy, endurance and usability evidence |
| G | Reproducible local package |
| H | Owner-facing decision with no automatic publication |

The [ticket rules](tickets/00_TICKET_SYSTEM.md) govern promotion, ownership and changes. [Requirement register](REQUIREMENTS.md) tracks coverage. The [ledger](../STATE.md) records current status.

| Wave | Ticket | Outcome | Depends on | Exclusive boundary |
| --- | --- | --- | --- | --- |
| A | [T000](tickets/T000_ABI.md) | Blood host boundary | None | `proof/abi/` |
| A | [T001](tickets/T001_MEDIA.md) | Concurrent media feasibility | None | `proof/media/` |
| A | [T026](tickets/T026_STIMULUS.md) | Independent F1 and F2 stimulus | None | `proof/fixture/` |
| B | [T002](tickets/T002_CONTRACT.md) | Freeze executable seams | [T000](tickets/T000_ABI.md), [T001](tickets/T001_MEDIA.md), [T026](tickets/T026_STIMULUS.md) | `shared/` |
| C | [T003](tickets/T003_CLOCK.md) | Active time mapping | [T002](tickets/T002_CONTRACT.md) | `core/clock/` |
| C | [T004](tickets/T004_SESSION.md) | Session state transitions | [T002](tickets/T002_CONTRACT.md) | `core/session/` |
| C | [T005](tickets/T005_DISPLAY.md) | Selected display capture | [T002](tickets/T002_CONTRACT.md) | `windows/display/` |
| C | [T006](tickets/T006_CAMERA.md) | Independent camera input | [T002](tickets/T002_CONTRACT.md) | `windows/camera/` |
| C | [T007](tickets/T007_AUDIO.md) | Independent endpoint capture | [T002](tickets/T002_CONTRACT.md) | `windows/audio/` |
| C | [T008](tickets/T008_GROUPS.md) | Commit playable track groups | [T002](tickets/T002_CONTRACT.md) | `store/groups/` |
| C | [T009](tickets/T009_EDITS.md) | Reversible project edits | [T002](tickets/T002_CONTRACT.md) | `store/edits/` |
| C | [T010](tickets/T010_START.md) | Source selection and consent | [T002](tickets/T002_CONTRACT.md) | `ui/start/` |
| C | [T011](tickets/T011_LIVE.md) | Presenter controls | [T002](tickets/T002_CONTRACT.md) | `ui/live/` |
| C | [T012](tickets/T012_FOCUS.md) | Opt-in focus cues | [T002](tickets/T002_CONTRACT.md) | `core/focus/` |
| C | [T013](tickets/T013_FRAME.md) | Deterministic composition | [T002](tickets/T002_CONTRACT.md) | `core/frame/` |
| C | [T014](tickets/T014_MIX.md) | Review audio mix | [T002](tickets/T002_CONTRACT.md) | `core/mix/` |
| C | [T015](tickets/T015_TIMELINE.md) | Correct a scene in review | [T002](tickets/T002_CONTRACT.md) | `ui/timeline/` |
| C | [T016](tickets/T016_EXPORT.md) | Flatten a saved revision | [T002](tickets/T002_CONTRACT.md) | `media/export/` |
| C | [T017](tickets/T017_RECOVER.md) | Open or salvage a project | [T002](tickets/T002_CONTRACT.md) | `store/recover/` |
| D | [T018](tickets/T018_RECORD.md) | Compose the recording path | [T003](tickets/T003_CLOCK.md), [T004](tickets/T004_SESSION.md), [T005](tickets/T005_DISPLAY.md), [T006](tickets/T006_CAMERA.md), [T007](tickets/T007_AUDIO.md), [T008](tickets/T008_GROUPS.md), [T010](tickets/T010_START.md), [T011](tickets/T011_LIVE.md), [T012](tickets/T012_FOCUS.md) | `host/record/` |
| D | [T019](tickets/T019_RENDER.md) | Shared preview and export renderer | [T013](tickets/T013_FRAME.md), [T014](tickets/T014_MIX.md) | `media/render/` |
| E | [T020](tickets/T020_STUDIO.md) | Open, repair and deliver | [T009](tickets/T009_EDITS.md), [T015](tickets/T015_TIMELINE.md), [T016](tickets/T016_EXPORT.md), [T017](tickets/T017_RECOVER.md), [T018](tickets/T018_RECORD.md), [T019](tickets/T019_RENDER.md) | `host/studio/` |
| F | [T021](tickets/T021_PRIVACY.md) | Independent privacy audit | [T020](tickets/T020_STUDIO.md) | `evidence/privacy/` |
| F | [T022](tickets/T022_SOAK.md) | Continuity and recovery audit | [T020](tickets/T020_STUDIO.md) | `evidence/soak/` |
| F | [T023](tickets/T023_USABILITY.md) | Interaction and accessibility review | [T020](tickets/T020_STUDIO.md) | `evidence/usability/` |
| G | [T024](tickets/T024_PACKAGE.md) | Portable offline distribution | [T021](tickets/T021_PRIVACY.md), [T022](tickets/T022_SOAK.md), [T023](tickets/T023_USABILITY.md) | `release/package/` |
| H | [T025](tickets/T025_RELEASE.md) | Independent release decision | [T024](tickets/T024_PACKAGE.md) | `evidence/release/` |
