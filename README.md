# bloom

An open-source desktop recorder for people who explain things on screen. Switch from a full camera introduction to a circular camera over a demo, then fix the switch or move the bubble **after** the take. Keep the original media on your computer.

**Core development.** The [clock](core/clock/clock.blood), [session controls](core/session/session.blood) and [frame planner](core/frame/frame.blood) are independently tested Blood modules. There is no desktop application or installer yet. [Run the checks](shared/README.md). Physical camera and audio synchronization is still unverified. Bloom targets Windows 11 x64 first, with Blood for recording logic and editing. Offline operation, no account, no watermark, no software time cap and no AI are product requirements.

- [Read the proposal and research](docs/01_INDEX.md)
- [Review the architecture decisions](docs/10_ARCHITECTURE_DECISION.md)
- [Find a ticket](docs/11_IMPLEMENTATION_PLAN.md) and [check the handoff](STATE.md)
- [Development rules](AGENTS.md) and [engineering standards](ENGINEERING.md)

Bloom code uses the [MIT license](LICENSE). The unchanged development references in [.agents](.agents/skills-catalog.md) retain their own terms. They are excluded from product builds.
