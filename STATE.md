# Bloom development state

[Foundation PR](https://github.com/ThunderKhan/bloom/pull/1) merged at 1dcc2346e06e1c9516efc79044800c31631e8738. Shared contract and isolated core work. No application or installer. [T000](https://github.com/ThunderKhan/bloom/pull/2) covers only the Windows x64 ABI. Windows 11 desktop certification remains outstanding. [T001](https://github.com/ThunderKhan/bloom/pull/3) passed the synthetic gate. The owner deferred physical verification to T018. No real-device pass has been recorded. See the [index](docs/01_INDEX.md).

Wave C has fifteen tested modules including synthetic rendering, delivery and recovery. Recorder integration is in draft. Preserve the T018 attended Windows 11 gate. T005 requires a separate explicit numbered monitor confirmation after the system picker. No real frame has passed from a capture adapter into the editor. Core test inputs and expected results are in the [verification guide](shared/README.md).

Trace source d1f303376587315f7f5e95c31d3fb66ea7a13cae. Expected .agents Git tree 3d3ef0ac35cb4d0e0804765c8869a7c1f007155d with 1,366 tracked files. Verify with git rev-parse HEAD:.agents and git ls-files .agents. Keep upstream internal references unchanged.

Only the integration coordinator edits this ledger. Assignment, evidence, blockers and each verified integration SHA belong here. Detailed handoffs live alongside the [tickets](docs/11_IMPLEMENTATION_PLAN.md).

| Ticket | Status | Owner | Reviewer | Worktree | Evidence | Integration |
| --- | --- | --- | --- | --- | --- | --- |
| [T000](docs/tickets/T000_ABI.md) | DONE | ABI builder | ABI reviewer | ticket/T000 | [two Windows jobs](https://github.com/ThunderKhan/bloom/actions/runs/52452882308) | PR #2 ea13969 |
| [T001](docs/tickets/T001_MEDIA.md) | DONE | Media builder | Media reviewer | ticket/T001 | [Synthetic Windows control](https://github.com/ThunderKhan/bloom/actions/runs/52455019163), physical evidence missing | PR #3 b8a72b3, physical follow-up T018 |
| [T026](docs/tickets/T026_STIMULUS.md) | DONE | Fixture builder | Fixture reviewer | ticket/T026 | [Windows stimulus](https://github.com/ThunderKhan/bloom/actions/runs/52455024377), Linux and fresh review passed | [PR #5](https://github.com/ThunderKhan/bloom/pull/5) |
| [T002](docs/tickets/T002_CONTRACT.md) | DONE | Contract builder | Contract reviewer | ticket/T002 | [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52491882444) | [PR #6](https://github.com/ThunderKhan/bloom/pull/6) 1c3603e |
| [T003](docs/tickets/T003_CLOCK.md) | DONE | Clock builder | Clock reviewer | ticket/T003 | [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52492405973) | [PR #7](https://github.com/ThunderKhan/bloom/pull/7) f8b1243 |
| [T004](docs/tickets/T004_SESSION.md) | DONE | Session builder | Session reviewer | ticket/T004 | [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52493042174) | [PR #8](https://github.com/ThunderKhan/bloom/pull/8) 40e826c |
| [T005](docs/tickets/T005_DISPLAY.md) | DONE | Display builder | Display reviewer | ticket/T005 | [Synthetic display checks](https://github.com/ThunderKhan/bloom/actions/runs/52495280110), devices deferred to T018 | [PR #13](https://github.com/ThunderKhan/bloom/pull/13) ba9200e |
| [T006](docs/tickets/T006_CAMERA.md) | DONE | Camera builder | Camera reviewer | ticket/T006 | [Synthetic camera checks](https://github.com/ThunderKhan/bloom/actions/runs/52494467544), hardware deferred to T018 | [PR #11](https://github.com/ThunderKhan/bloom/pull/11) 33d3b69 |
| [T007](docs/tickets/T007_AUDIO.md) | DONE | Audio builder | Audio reviewer | ticket/T007 | [Synthetic audio checks](https://github.com/ThunderKhan/bloom/actions/runs/52544785325), devices deferred to T018 | [PR #14](https://github.com/ThunderKhan/bloom/pull/14) c5b4aba |
| [T008](docs/tickets/T008_GROUPS.md) | DONE | Groups builder | Groups reviewer | ticket/T008 | [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52547153109) | [PR #19](https://github.com/ThunderKhan/bloom/pull/19) 45dde7c |
| [T009](docs/tickets/T009_EDITS.md) | DONE | Edits builder | Edits reviewer | ticket/T009 | [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52547194273) | [PR #18](https://github.com/ThunderKhan/bloom/pull/18) ddedc00 |
| [T010](docs/tickets/T010_START.md) | DONE | Start builder | Start reviewer | ticket/T010 | [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52602984380) | [PR #23](https://github.com/ThunderKhan/bloom/pull/23) 996905a |
| [T011](docs/tickets/T011_LIVE.md) | DONE | Live builder | Live reviewer | ticket/T011 | [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52602643741) | [PR #22](https://github.com/ThunderKhan/bloom/pull/22) 5b4d77b |
| [T012](docs/tickets/T012_FOCUS.md) | DONE | Focus builder | Focus reviewer | ticket/T012 | [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52546531942) | [PR #17](https://github.com/ThunderKhan/bloom/pull/17) 20db5c9 |
| [T013](docs/tickets/T013_FRAME.md) | DONE | Frame builder | Frame reviewer | ticket/T013 | [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52492965992) | [PR #9](https://github.com/ThunderKhan/bloom/pull/9) 486d2fb |
| [T014](docs/tickets/T014_MIX.md) | DONE | Mix builder | Mix reviewer | ticket/T014 | [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52546217675) | [PR #16](https://github.com/ThunderKhan/bloom/pull/16) f71f65a |
| [T015](docs/tickets/T015_TIMELINE.md) | DONE | Timeline builder | Timeline reviewer | ticket/T015 | [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52603439921) | [PR #24](https://github.com/ThunderKhan/bloom/pull/24) bae31bf |
| [T016](docs/tickets/T016_EXPORT.md) | DONE | Export builder | Export reviewer | ticket/T016 | [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52681955274) | [PR #27](https://github.com/ThunderKhan/bloom/pull/27) 1916b77 |
| [T017](docs/tickets/T017_RECOVER.md) | DONE | Recovery builder | Recovery reviewer | ticket/T017 | [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52681992912) | [PR #28](https://github.com/ThunderKhan/bloom/pull/28) 08586d9 |
| [T018](docs/tickets/T018_RECORD.md) | BLOCKED | Recorder builder | Recorder reviewer | ticket/T018 | Attended Windows 11 trial required | [Draft #26](https://github.com/ThunderKhan/bloom/pull/26) |
| [T019](docs/tickets/T019_RENDER.md) | DONE | Render builder | Render reviewer | ticket/T019 | [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52603038461) | [PR #21](https://github.com/ThunderKhan/bloom/pull/21) 32bb0bb |
| [T020](docs/tickets/T020_STUDIO.md) | DRAFT | Unassigned | Unassigned | Pending | None | Pending |
| [T021](docs/tickets/T021_PRIVACY.md) | DRAFT | Unassigned | Unassigned | Pending | None | Pending |
| [T022](docs/tickets/T022_SOAK.md) | DRAFT | Unassigned | Unassigned | Pending | None | Pending |
| [T023](docs/tickets/T023_USABILITY.md) | DRAFT | Unassigned | Unassigned | Pending | None | Pending |
| [T024](docs/tickets/T024_PACKAGE.md) | DRAFT | Unassigned | Unassigned | Pending | None | Pending |
| [T025](docs/tickets/T025_RELEASE.md) | DRAFT | Unassigned | Unassigned | Pending | None | Pending |
