# Shared examples v1

Use [contract v1](../docs/contract.md) for behavior, [the project model](../docs/STORAGE.md) for persistence, and [the plan](../docs/11_IMPLEMENTATION_PLAN.md) for exclusive module paths. Ticket owners work inside their named path and independent tests. Shared changes require coordinator review. The test data in v1.json describes one session. Never import the Python checker into production or use its answers to generate output.

Run from a clean Git checkout with Git and Python 3.12. No third-party Python packages, credentials or network are needed.

~~~sh
python shared/check.py
~~~

This checks two reference cases, negative controls and the repository ledger. F1 has 2 + 4 active seconds, so expect 6 × 30 frames and 6 × 48,000 mono samples. F2 keeps 4 seconds, 120 frames. Output 1.1 s is 100 ms after the split, halfway through a 200 ms fade. Output 2.2 s finishes the zoom-in. Output 3.4 s ends its return. The [Blood raw stimulus](../proof/fixture/README.md) supplies independent pixels and samples.

The snapshot and event use one session ID and generation. Treat stale messages as discarded without writes. Intent triples model the indicated successful acknowledgements and refusal examples only. A pending Stop reuses its result. Simulated devices have no permissions. On a real call native code owns the handle and both non-overlapping views through return only. See [T000](../proof/abi/README.md) for the actual C probe. Zero signals rejection. No native pointers are retained. A version bump requires new examples and explicit owner coordination.

## Native checks

Windows x64 CI downloads [Blood 0.0.26](https://github.com/anomalyco/blood/releases/tag/v0.0.26) once and verifies the release digest. Cache the extracted archive including std-store. Use LLVM 20.1.8, Windows SDK 10.0.26100.0 and the x64 VS desktop tools. With the compiler on PATH run the following from the root in PowerShell 7.4+. Use an unused temporary directory for output.

~~~powershell
$PSNativeCommandUseErrorActionPreference = $true
python shared/check.py
Push-Location proof/fixture
blood check
blood lint
blood build --offline -o "$env:TEMP\bloom-fixture.exe"
python verify.py "$env:TEMP\bloom-fixture.exe"
Pop-Location
~~~

Core modules live under core, each with its own package.blood. For every such package run blood check, blood lint, blood test --engine vm and blood test --engine native in its own directory. CI does this automatically. Synthetic checks cannot sign off device performance. The [attended gate](../proof/media/README.md) must pass at T018.
