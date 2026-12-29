# Local execution and installation

**Current checkout:** Core modules and feasibility probes are available. Follow the [offline test guide](../shared/README.md) to run the checks. There is no desktop application build yet. Read [state](../STATE.md) before starting. These are acceptance instructions for the planned distribution.

## End user

1. Obtain the approved Windows x64 archive and compare its SHA-256 against the issuer's published digest using PowerShell Get-FileHash. Check reported signature status. Stop on mismatch or unknown provenance. Do not bypass platform warnings.
2. Extract to a user-writable directory outside any project. Start Bloom.exe as a normal user. No sign-in, package manager, administrator elevation or network connection should be requested. The portable directory must contain every approved non-OS runtime.
3. Use a supported Windows 11 x64 build with a D3D11 device, Windows Graphics Capture, Media Foundation H.264/AAC transforms and local NTFS storage. Use one SDR landscape display up to 1920×1080. Optional inputs need Windows desktop camera or mic permission. Missing media components or unsupported encoders must result in actionable diagnostics.
4. Check the proposed folder and capacity. Adjust countdown and reduced motion in Settings. Privacy choices are per take. Follow [walkthrough A](WORKFLOWS.md). Reopen using Open project on the .bloom folder. No cloud restore is available.
5. Close Bloom before copying a complete project. Keep a second copy before upgrading. Extract a verified update to a new folder. If a project version is newer, use a compatible reader. Remove the application directory to uninstall. Review LocalAppData/Bloom and custom save folders separately. Removing preferences resets settings. Do not delete Projects unintentionally.

## Troubleshooting

| Symptom | First safe action |
| --- | --- |
| Permission denied | Check Windows privacy settings, then retry explicitly or disable the optional source |
| Missing encoder or HDR | Choose a supported SDR mode or compatible host. Never download a codec silently |
| Hotkey occupied | Use tray controls and inspect shortcut status before starting |
| Unavailable device | Reconnect and confirm the exact source. Start a new take after forced stop |
| Low disk | Preserve the project, free space elsewhere, then open recovery |
| Invalid project | Keep an untouched copy. Use the reported version or verified backup |
| No system audio | Verify the selected playback endpoint. Protected audio may be absent |

## Developer bring-up after approval

T000 follows [Blood's Windows guide](https://github.com/anomalyco/blood/blob/dev/docs/windows-bootstrap.md). Record the exact Windows build, x64 Blood release or pinned source, compiler digest, Clang 16+ and lld-link path, SDK and C++/WinRT setup. Check tool versions, test a clean native build, then repeat from another clean user profile. Record actual commands including environment, runtime files and removal steps. T002 locks the verified invocation for subsequent tickets and CI. T024 replaces provisional package directions with tested names, hashes and reproduction steps. Users never need the compiler.
