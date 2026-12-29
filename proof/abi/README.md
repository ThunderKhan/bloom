# T000 native boundary experiment

Use a clean disposable Windows x64 profile with Visual Studio C++ Build Tools, Windows SDK 10.0.26100.0, LLVM 20.1.8 at the standard path and PowerShell 7.4+. From the repository root run:

~~~powershell
pwsh -NoProfile -File proof/abi/windows.ps1
~~~

Run separately on two fresh profiles. The script downloads only the [pinned Blood release](https://github.com/anomalyco/blood/releases/tag/v0.0.26), checks the published Windows SHA-256 before extraction, builds against the generated C header and removes its temporary tool and binary directory on exit. Discard the test profile to remove compiler caches. No media or devices are involved. See the [FFI guide](https://github.com/anomalyco/blood/blob/v0.0.26/docs/guide/ffi.md) and [Windows reference](https://github.com/anomalyco/blood/tree/v0.0.26/tools/verify/windows-abi).

The host owns one native event at a time. The high bits of its serial detect truncation, and stale and duplicate releases must fail. The view contains an embedded NUL and a four-byte flower. The declared length is untrusted, while the C caller must provide correct capacities and disjoint storage. Check 100 round trips, 400 rejected inputs with untouched output and no trap, and equal process handle counts after runtime warmup. Any failed assertion exits nonzero. This does not test UI, callbacks or concurrency.

## Supplemental Linux check

From proof/abi with [Blood 0.0.26](https://github.com/anomalyco/blood/releases/tag/v0.0.26) on PATH, Clang 16+ and a C compiler:

~~~sh
set -eu
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
blood check
blood lint
blood build bloom_probe --offline --emit cdylib --emit-header "$out/abi.h" -o "$out/abi.so"
cc -std=c11 -Wall -Wextra -Werror -I"$out" host.c "$out/abi.so" -o "$out/host"
"$out/host"
~~~

Linux counts file descriptors using procfs, including the directory itself. It cannot certify Windows. The initial Linux experiment used Zig 0.14.1's Clang 19.1.7 for Blood objects with target spelling adapted for Zig and GCC for the shared link. The normal recipe above assumes standalone Clang.
