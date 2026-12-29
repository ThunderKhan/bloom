# Bloom specification index

Approved documentation baseline. Start with the [state ledger](../STATE.md). The first Blood modules are available for [isolated testing](../shared/README.md). Desktop integration is still ahead.

| Decision or task | Read |
| --- | --- |
| What problem is worth solving? | [Product requirements](02_PRD.md), [evidence and competition](RESEARCH.md), [MVP boundary](03_MVP.md) |
| How will someone record and correct a take? | [Walkthroughs](WORKFLOWS.md), [visual and interaction rules](05_UI_UX.md) |
| What exactly must ship? | [Requirement register](REQUIREMENTS.md), [roadmap and ticket links](11_IMPLEMENTATION_PLAN.md) |
| Why this stack? | [Decision record](10_ARCHITECTURE_DECISION.md), [technical design, frontend and backend](04_TRD.md) |
| What can parallel owners rely on? | [Contract v1 and fixtures](contract.md), [data model and storage](STORAGE.md) |
| How does the user stay in control? | [Privacy and threat review](SECURITY.md), [offline installation and settings](GETTING_STARTED.md) |
| What is enough evidence? | [QA and budgets](06_VERIFICATION.md), [checks and release rules](09_CI.md) |
| How is work coordinated? | [Agent guide](../AGENTS.md), [engineering](../ENGINEERING.md), [ticket process](tickets/00_TICKET_SYSTEM.md), [template](tickets/01_TEMPLATE.md) |

The PRD sets intent. The register defines release outcomes. The contract owns timing, errors and geometry. Storage owns persistence. Verification owns thresholds. If a ticket conflicts with a shared rule, pause the disputed change and reconcile both before implementation.
