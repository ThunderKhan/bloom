# Release requirement register

FR indicates user-visible functionality. NFR includes platform, reliability, privacy and delivery constraints. IDs are stable. The linked primary ticket owns the evidence for each rule and inherits the named spec details. Detailed thresholds live in [QA](06_VERIFICATION.md). All gates are required.

| ID | Normative outcome | Owner ticket | Details |
| --- | --- | --- | --- |
| NFR-000 | A pinned Blood build must exchange typed actions with a Windows host and release borrowed resources. | [T000](tickets/T000_ABI.md) | [10_ARCHITECTURE_DECISION](10_ARCHITECTURE_DECISION.md#decision-gates) |
| NFR-001 | The native stack must sustain independently decodable synthetic chunks. Physical confirmation belongs to T018. | [T001](tickets/T001_MEDIA.md) | [10_ARCHITECTURE_DECISION](10_ARCHITECTURE_DECISION.md#decision-gates) |
| NFR-026 | Reproducible synthetic input must expose leaked pause content and a synchronized marker. | [T026](tickets/T026_STIMULUS.md) | [Verification](06_VERIFICATION.md) |
| NFR-002 | Owners must reproduce one versioned interface and fixture pack before branching. | [T002](tickets/T002_CONTRACT.md) | [contract](contract.md#commands) |
| NFR-003 | All tracks must use active session time across pauses and segment boundaries. | [T003](tickets/T003_CLOCK.md) | [contract](contract.md#time) |
| FR-004 | A single coordinator must accept only valid lifecycle operations and serialize shutdown. | [T004](tickets/T004_SESSION.md) | [contract](contract.md#commands) |
| FR-005 | Only the explicitly selected SDR display may supply screen frames. | [T005](tickets/T005_DISPLAY.md) | [04_TRD](04_TRD.md#local-backend) |
| FR-006 | An optional camera must provide a separate calibrated stream even under a hidden scene. | [T006](tickets/T006_CAMERA.md) | [04_TRD](04_TRD.md#local-backend) |
| FR-007 | Microphone and playback mix must be separately selectable and synchronized. | [T007](tickets/T007_AUDIO.md) | [04_TRD](04_TRD.md#local-backend) |
| NFR-008 | Each common checkpoint must reference finalized media for every selected track. | [T008](tickets/T008_GROUPS.md) | [STORAGE](STORAGE.md#write-protocol) |
| FR-009 | Changing a scene, trim, motion or gain must preserve the original take. | [T009](tickets/T009_EDITS.md) | [STORAGE](STORAGE.md#write-protocol) |
| FR-010 | A new user must confirm the target, inputs and storage before a take. | [T010](tickets/T010_START.md) | [05_UI_UX](05_UI_UX.md#surfaces) |
| FR-011 | A presenter must switch scenes and reach Stop without embedding controls in the recording. | [T011](tickets/T011_LIVE.md) | [05_UI_UX](05_UI_UX.md#controls-and-accessibility) |
| FR-012 | Presenters must be able to mark a target and optionally suggest zooms from clicks. | [T012](tickets/T012_FOCUS.md) | [contract](contract.md#frame-plan) |
| FR-013 | Preview and export must agree on transforms at any project time. | [T013](tickets/T013_FRAME.md) | [contract](contract.md#frame-plan) |
| FR-014 | Each enabled audio track must have a reversible gain and mute setting. | [T014](tickets/T014_MIX.md) | [04_TRD](04_TRD.md#delivery-contract) |
| FR-015 | A presenter must correct framing and audio using the keyboard or direct manipulation. | [T015](tickets/T015_TIMELINE.md) | [05_UI_UX](05_UI_UX.md#interaction-matrix) |
| FR-016 | A user must receive one independently playable MP4 containing only the intended output. | [T016](tickets/T016_EXPORT.md) | [04_TRD](04_TRD.md#delivery-contract) |
| NFR-017 | Users must reopen a valid take or salvage only the contiguous verified prefix. | [T017](tickets/T017_RECOVER.md) | [STORAGE](STORAGE.md#recovery-and-lifecycle) |
| FR-018 | A real offline desktop session must produce an editable synchronized take. | [T018](tickets/T018_RECORD.md) | [04_TRD](04_TRD.md#local-backend) |
| FR-019 | The same source time must yield the same scene and mix when seeking or exporting. | [T019](tickets/T019_RENDER.md) | [04_TRD](04_TRD.md#local-backend) |
| FR-020 | One desktop flow must go from Stop or Open through recovery, review and delivery. | [T020](tickets/T020_STUDIO.md) | [WORKFLOWS](WORKFLOWS.md#a-product-demo) |
| NFR-021 | Every persisted or transmitted field must be explained by consent and delivery rules. | [T021](tickets/T021_PRIVACY.md) | [SECURITY](SECURITY.md#trust-and-consent) |
| NFR-022 | The integrated recorder must meet duration, synchronization, resource and recovery targets. | [T022](tickets/T022_SOAK.md) | [06_VERIFICATION](06_VERIFICATION.md#release-budgets) |
| NFR-023 | Users must understand hidden tracks and complete an accessible independent export. | [T023](tickets/T023_USABILITY.md) | [06_VERIFICATION](06_VERIFICATION.md#release-budgets) |
| NFR-024 | A clean Windows user must extract, run, upgrade and remove Bloom offline. | [T024](tickets/T024_PACKAGE.md) | [GETTING_STARTED](GETTING_STARTED.md#end-user) |
| NFR-025 | The owner must receive a reproducible go or no-go recommendation for one candidate. | [T025](tickets/T025_RELEASE.md) | [09_CI](09_CI.md) |

## Cross-cutting acceptance matrix

The primary ticket defines local proof. These combined checks prevent a passing component from masking a broken workflow. Ticket numbers below refer to the [linked plan](11_IMPLEMENTATION_PLAN.md).

| Promise | Producers | Independent proof |
| --- | --- | --- |
| Local only, no model runtime, telemetry, account, paywall or remote assets | T002, T010, T020, T024 | T021 network and consent audit, T025 inventory and clean offline run |
| No imposed recording length or watermark | T004, T008, T016 | T022 one-hour take plus review of duration checks, T025 decoded video inspection |
| Screen, bubble, presenter and split without double overlays | T005, T006, T011, T013 | T018 raw track inspection and T023 scene correction |
| No retained paused media or click history without consent | T003, T004, T007, T012 | T018 F1 and T021 file inventory |
| Reversible zoom, layout, trim and sound | T009, T012–T015 | T019 landmark checks and T020 reopen on F2 |
| Lock, storage, resource loss and recovery | T004, T008, T017 | T018 fault handling, T022 survival and T025 journey D |
| Accessible controls and understandable active input state | T010, T011, T015, T020 | T023 role trials and focus matrix |
| Intended media only in exported MP4 | T014, T016, T019 | T020 A–D, T021 metadata and T025 independent playback |
| Maintainable builds and bounded dependencies | T000–T002, T024 | T025 reproduces the candidate and verifies notices |
