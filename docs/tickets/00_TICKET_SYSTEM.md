# Bloom ticket system

Local Markdown, adapted from Trace. No automatic GitHub issues. [Plan](../11_IMPLEMENTATION_PLAN.md) gives sequencing. [State](../../STATE.md) is the coordinator's integration ledger. [Register](../REQUIREMENTS.md) maps every tracked outcome to its owning ticket. Add a new stable sequential ID using the [template](01_TEMPLATE.md). Never renumber. Change the mapping with the ticket.

## Lifecycle

DRAFT → READY → IN_PROGRESS → IN_REVIEW → DONE. This proposal starts DRAFT pending adoption. Once merged and authorized, the coordinator promotes a ticket to READY when all listed dependencies have passed and are integrated into its baseline and contracts are understood. No waiting on peers in the same wave. Assign one builder, one fresh reviewer, paths and a clean SHA before IN_PROGRESS. Review requires the actual commit, checks and limitations. DONE requires independent PASS plus recorded integration status. Full release remains gated separately. BLOCKED needs a reason, owner and observable exit. CANCELLED requires recorded scope removal and dependent reconciliation. Reopen on a regression.

## Isolation

Use one context and worktree per outcome. For example, after approval and with main at the agreed baseline:

~~~sh
git worktree add -b ticket/T000 ../bloom-T000 main
git worktree add -b ticket/T001 ../bloom-T001 main
git worktree list
~~~

Each owner may change their ticket, owned module and matching tests under tests/TNNN. Boundaries describe future paths. The coordinator alone changes shared build configuration, registrations, ledger and global specs, or delegates a named edit once. T002 is that delegation for contracts and checks. T024 owns the installation guide update. Integrators wire modules through dedicated entry points. For cross-boundary fixes return a failing fixture to the module owner. Agree and version changes before rebasing affected branches. No shared writable checkout.

## Verification and handoff

Use hand-labeled fixtures and interfaces when dependencies are independent. A fake demonstrates only the stated seam. Real capture, review and release gates require combined artifacts. Report actual commands, expected and observed behavior, negative paths, revision and limitations. A fresh reviewer independently checks the ticket and returns PASS, FAIL or INCONCLUSIVE. Include the evidence in the ticket or linked PR and use the [handoff](../../ENGINEERING.md#standard-handoff). Only the coordinator reconciles central state. Never merge without approval.
