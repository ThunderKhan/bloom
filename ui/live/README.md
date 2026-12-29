# Presenter controls

Build from ui/live in the x64 developer prompt with SDK 10.0.26100.0.

~~~cmd
cl /nologo /std:c++20 /EHsc /W4 test.cpp user32.lib shell32.lib gdi32.lib
test.exe
~~~

Run on an isolated Windows desktop with Ctrl+Alt+1 and S free. The test reserves 1 to model a collision and sends synthetic messages to real native controls. It expects the F1 snapshot at 3 s, four acknowledged layouts, hidden track warnings, stale reply rejection, blocked incompatible actions, refusal feedback and Stop during Resume. No devices, keystroke collection or media.

Use a fresh Strip on the host UI thread per take. Call prepare before starting capture. Supply true only for a previously verified exclusion path. Report availability().help() during setup even when hidden. Require availability().ready with an independently tested Stop key or tray route before opening devices. Abort if begin fails. Feed messages through IsDialogMessageW with handle() before dispatch. Feed ordered v1 acknowledgements including pending and failed commands. Queue Stop even during another request. The host resolves the default scene geometry and current mark anchor, owns finalization and fault recovery, and must stop on loss of the last verified fallback. Call close on cancellation or teardown.

Only attach a composed thumbnail as a child of a non-null previewHost(). Never open a second overlay. T018 must check actual desktop exclusion and decoded source pixels, shell restart and double-click, real shortcut delivery and focus mark mapping. T023 must check keyboard focus, Narrator and DPI/high contrast on attended desktops.
