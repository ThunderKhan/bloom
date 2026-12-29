# Bloom engineering guidelines

## Principles

Prefer one readable path for a single user-visible behavior. Keep the compiler pinned. Use explicit units in names, typed states and exhaustive error handling. Format with the verified toolchain. No speculative interfaces, global mutable capture state, unbounded collections on the hot path or catch-and-ignore errors. Favor a short pure time or geometry calculation over device-dependent logic. Document the reason for invariants and unusual platform workarounds.

## Non-negotiable contracts

- [State and time](docs/contract.md) belong to Blood. The native host owns OS lifetimes. Release every handle on every exit. No exceptions or shared allocation ownership across the boundary.
- [Storage](docs/STORAGE.md) is append-first for media and revisioned for edits. A sealed take is immutable. No partial group or stale preview is a success. Fail visibly and preserve the original.
- [Consent](docs/SECURITY.md) is per source and take. No external service or AI product features. Dependency changes require evidence, license and offline impact review, one manifest owner and a rollback path.
- Update linked documentation and tests in the same change as behavior. Preserve the complete development snapshot and all upstream notices.

## Playbooks

| Work | Expected sequence |
| --- | --- |
| Investigation | Reproduce read-only, record source and revision, separate observed results from hypotheses |
| Feasibility | Fix a pass predicate, use isolated disposable inputs, report contrary evidence and stop at a no-go |
| Feature | Agree on examples, add failing boundary and success checks, implement a narrow slice and run it |
| Bug | Minimize reproduction, isolate root cause, retain a regression test and check adjacent states |
| Refactor | Establish behavior first, compare before and after, avoid unrelated reformatting |
| Performance | Same machine, build and input, record distributions, counters and tradeoffs, verify identical outputs first |
| Integration | Reconcile through one owner, rerun real devices and combined negative paths, update ledger |

## Branches and review

Use ticket/TNNN off the coordinator's approved SHA in a separate worktree. Keep one concern per commit, for example “T013 clamp focus at display edges”. Review a small PR against the designated integration baseline, normally main. State reason, behavior, affected contracts, risks, test evidence, limitations and rollback. No force pushes, unrelated edits, automatic merges or branch cleanup. Escalate conflicting shared edits. Revert through an approved focused PR without migrating or deleting user projects.

Reviewer checks actual head, behavior against independent expected values, concurrency, cleanup, accessibility, performance and privacy impact. Record file and reproduction steps for each issue. Correct and retest before PASS. Verify required [CI and attended checks](docs/09_CI.md) at the applicable head before requesting owner approval. Block when evidence is missing. No relaxed assertions to obtain a green run.

## Standard handoff

Report ticket, scope, owner, baseline, branch/worktree, candidate SHA, changed paths, decisions, reproduction commands, fixtures, observed and expected results, remaining risks, fresh reviewer verdict, integration reference and next action. Label planned, measured and inferred statements. No personal paths, tokens or captured content.

## Attribution and upstream license

Adapted engineering principles and workflow concepts from [pstack](https://github.com/cursor/plugins/tree/main/pstack) by Lauren Tan. Bloom adapts the Trace workflow for local recording. No endorsement is implied. The upstream [license](https://github.com/cursor/plugins/blob/main/pstack/LICENSE) applies to the incorporated material:

```text
MIT License

Copyright (c) 2026 Lauren Tan

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```
