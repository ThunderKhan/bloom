# Camera worker

Run on a dedicated COM MTA worker inside the host MFStartup/MFShutdown lifetime. Supply the exact Media Foundation symbolic link from explicit selection for this take. Do not log it. No default lookup or fallback. Use a fresh stop source per invocation. Request stop from an MTA control worker and join before changing generation. Opening can block until the driver responds. Cancellation during read requests media source shutdown. Verify driver unblock latency at T018.

Pass a nonnegative monotonic microsecond clock shared with the session. First arrival anchors source time. Relative drift or delivery jitter beyond 80 ms stops capture. This cannot measure constant camera latency. Compare a physical flash with the reference at T018. Blood applies the start barrier, pauses and output sampling. Keep the worker active for hidden camera scenes.

The preview and track writer share a synchronous borrowed RGB32 IMFSample. Honor actual buffer stride and orientation. Copy required pixels before returning. Never retain the sample. Return false on backpressure. The worker holds one frame. Integration must fence stale generations and keep preview separate from writer admission. Only the negotiated default mode is checked. Unsupported defaults require reconfiguration even when another mode exists.

From a VS x64 tools prompt in this directory run the cl command in [camera.yml](../../.github/workflows/camera.yml) then test.exe. The test links the Windows reader but opens no devices. It injects generated patches and verifies release, continuity and failure handling. Live preview UI and real timing are outside this isolated test.
