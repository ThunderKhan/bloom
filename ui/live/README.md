# Presenter controls

Build from ui/live in the x64 developer prompt with SDK 10.0.26100.0.

~~~cmd
cl /nologo /std:c++20 /EHsc /W4 test.cpp user32.lib shell32.lib gdi32.lib
test.exe
~~~

Run on an isolated Windows desktop with Ctrl+Alt+1, P and S free. The test reserves 1 and P to model conflicts. It sends the tray callback to the hidden dialog, inspects the real Windows menu and simulates the shell and menu choice. It checks the F1 snapshot at 3 s, all four layouts, track warnings, stale replies, unavailable actions and refusal feedback. It queues Stop behind Resume, delivers pending and completed Resume replies and checks that only Stop failure permits retry. Tests also verify 40 logical px button heights, the current layout check mark and accelerator labels against actual shortcut registrations. No devices, keystroke collection or media.

Use a fresh Strip on the host UI thread per take. Call prepare before starting capture. Supply true only for a previously verified exclusion path. Report availability().help() during setup even when hidden. Check availability().readyFor with the selected sources and an independently tested Stop key or tray route before opening devices. When the strip is hidden and an applicable shortcut conflicts, a tested tray menu is required. Right-click the Bloom flower for all controls or double-click to stop. Abort if begin fails. Feed messages through IsDialogMessageW with handle() before dispatch. Feed ordered v1 acknowledgements including pending and failed commands. Queue Stop even during another request. Deliver one completion per accepted command in order. A failed Stop returns a fault with no pending command. A successful Stop leaves the live state. The host resolves the default scene geometry and current mark anchor, owns finalization and fault recovery, and must stop on loss of the last verified fallback. Call close on cancellation or teardown.

Only attach a composed thumbnail as a child of a non-null previewHost(). Never open a second overlay. T018 must check actual desktop exclusion and decoded source pixels, shell restart, tray menu access with conflicting shortcuts, menu visibility in captured pixels and double-click, real shortcut delivery and focus mark mapping. T023 must check keyboard focus, Narrator and DPI/high contrast on attended desktops.
