"""T001 offline fixture. Only generates synthetic media. Requires FFmpeg and ffprobe."""

import argparse
from array import array
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

RATE = 30
GROUP = 150
FF = ["ffmpeg", "-nostdin", "-v", "error", "-xerror", "-threads", "1"]
PROBE = ["ffprobe", "-v", "error", "-of", "json"]


def check(ok, reason):
    if not ok:
        raise ValueError(reason)


def run(*args):
    return subprocess.check_output(list(map(str, args)), timeout=120)


def numbered(tick, camera):
    # Ten binary digits, then the flash and source ID. Read centers after decode.
    bits = [tick >> i & 1 for i in range(10)] + [tick % GROUP == 60, camera]
    row = b"".join(bytes([235 if bit else 16]) * 16 for bit in bits)
    return row * 64


def encoder_supported(name):
    return any(row.split()[1:2] == [name] for row in
               run(*FF, "-encoders").decode().splitlines())


def encode(folder, source, interrupt=False, rolling=True):
    target = folder / (source + "-%d.mp4" if rolling else source + ".mp4")
    args = [*FF, "-f", "rawvideo", "-pix_fmt", "gray", "-s", "192x64",
            "-framerate", str(RATE), "-i", "pipe:0", "-c:v", "libx264",
            "-threads", "1", "-preset", "ultrafast", "-tune", "zerolatency",
            "-g", str(GROUP), "-pix_fmt", "yuv420p"]
    if rolling:
        args += ["-f", "segment", "-segment_time", "5", "-reset_timestamps", "1"]
    with subprocess.Popen([*args, target], stdin=subprocess.PIPE) as writer:
        try:
            for tick in range(375 if interrupt else 900):
                writer.stdin.write(numbered(tick, source == "camera"))
            if interrupt:
                writer.stdin.flush()
                writer.kill()
                check(writer.wait(timeout=10) != 0, "writer already exited")
            else:
                writer.stdin.close()
                check(writer.wait(timeout=30) == 0, "encode failed")
        finally:
            if writer.poll() is None:
                writer.kill()


def inspect(path, first, count, camera=False):
    meta = json.loads(run(*PROBE, "-select_streams", "v:0", "-show_entries",
                          "stream=codec_name:frame=key_frame,best_effort_timestamp_time",
                          path))
    frames = meta["frames"]
    check(meta["streams"][0]["codec_name"] == "h264", "expected H.264")
    check(len(frames) == count and frames[0]["key_frame"] == 1, "count or first keyframe")
    pixels = run(*FF, "-i", path, "-vf", "crop=192:16:0:0", "-pix_fmt", "gray",
                 "-fps_mode", "passthrough", "-f", "rawvideo", "-")
    check(len(pixels) == count * 192 * 16, "incomplete decode")
    flashes = []
    for i, frame in enumerate(frames):
        pts = float(frame["best_effort_timestamp_time"])
        check(abs(pts - i / RATE) < 0.001, f"timestamp mismatch at {i}")
        start = (i * 16 + 8) * 192 + 8
        marks = [pixels[start + bit * 16] > 128 for bit in range(12)]
        value = sum(1 << j for j in range(10) if marks[j])
        check(value == first + i and marks[11] == camera, f"wrong frame at {i}")
        if marks[10]:
            flashes.append(pts)
    check(flashes == [2.0 + 5 * n for n in range(count // GROUP)], "flash schedule")
    return flashes


def within_budget(offset_samples):
    return abs(offset_samples) <= 3840  # 80 ms at 48 kHz


def export(folder):
    manifest = folder / "screen.txt"
    manifest.write_text("".join(f"file 'screen-{i}.mp4'\n" for i in range(6)))
    target = folder / "export.mp4"
    concat = [*FF, "-f", "concat", "-i", manifest]
    if (folder / "tone.mp4").exists():
        run(*concat, "-i", folder / "tone.mp4", "-map", "0:v", "-map", "1:a", "-c", "copy", target)
    else:
        run(*concat, "-f", "lavfi", "-i",
            r"aevalsrc=if(lt(mod(t+3\,5)\,0.1)\,0.5*sin(2*PI*1000*t)\,0):s=48000:d=30",
            "-c:v", "copy", "-c:a", "aac", "-ac", "2", "-b:a", "160k", target)
    check(run("ffprobe", "-v", "error", "-select_streams", "a", "-show_entries",
              "stream=codec_name", "-of", "csv=p=0", target).strip() == b"aac", "expected AAC")
    flashes = inspect(target, 0, 900)
    drift = pulse_offset(target, flashes)
    check(within_budget(drift), "AAC offset exceeds 80 ms")
    print(f"AAC pulse offset {drift / 48:.1f} ms (10 ms bins)")
    delayed = folder / "delayed.mp4"
    run(*FF, "-i", target, "-itsoffset", "0.200", "-i", target,
        "-map", "0:v", "-map", "1:a", "-c", "copy", delayed)
    check(pulse_offset(delayed, flashes, remux=True) > 3840, "delayed audio was not detected")


def pulse_offset(target, flashes, remux=False):
    # Raw PCM loses its presentation origin. Restore it and reject gaps.
    timing = json.loads(run(*PROBE, "-select_streams", "a:0", "-show_entries",
                            "stream=time_base,sample_rate:frame=pts,nb_samples", target))
    stream = timing["streams"][0]
    check(stream["time_base"] == "1/48000" and stream["sample_rate"] == "48000",
          "expected one tick per 48 kHz sample")
    origin = cursor = int(timing["frames"][0]["pts"])
    for frame in timing["frames"]:
        check(int(frame["pts"]) == cursor, "discontinuous AAC timestamps")
        cursor += int(frame["nb_samples"])
    data = array("h", run(*FF, "-i", target, "-vn", "-ac", "1",
                         "-ar", "48000", "-f", "s16le", "-"))
    if sys.byteorder != "little":
        data.byteswap()
    onsets = []
    for i in range(0, len(data), 480):
        loud = max(map(abs, data[i:i+480])) > 2500
        if loud and (not onsets or i - onsets[-1] > 12000):
            onsets.append(i)
    check(len(onsets) == len(flashes), "wrong pulse count")
    check(len(data) == cursor - origin, "AAC decoded length")
    check(abs(len(data) - 30 * 48000) <= (2048 if remux else 1024), "AAC duration outside padding allowance")
    return max(abs(origin + a - round(b * 48000)) for a, b in zip(onsets, flashes))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--native", type=Path, help="probe.cpp synthetic output directory")
    parser.add_argument("--kill-test", type=Path, help="synthetic probe executable")
    args = parser.parse_args()
    for sign in (-1, 1):
        check(within_budget(sign * 3840), "80 ms is inclusive")
        check(not within_budget(sign * 3841), "one sample beyond the limit")
    print(run("ffmpeg", "-version").decode().splitlines()[0])
    check(not encoder_supported("missing_bloom_encoder"), "negative preflight")
    check(encoder_supported("libx264") and encoder_supported("aac"), "encoders unavailable")
    with TemporaryDirectory() as work:
        folder = Path(work)
        if args.native:
            (folder / "tone.mp4").write_bytes((args.native / "tone.mp4").read_bytes())
            # Copy the fixture files only. Never write into a supplied directory.
            for source in ["screen", "camera"]:
                for i in range(6):
                    name = f"{source}-{i}.mp4"
                    (folder / name).write_bytes((args.native / name).read_bytes())
        else:
            with ThreadPoolExecutor(2) as pool:
                list(pool.map(lambda name: encode(folder, name), ["screen", "camera"]))
        for source in ["screen", "camera"]:
            for i in range(6):
                inspect(folder / f"{source}-{i}.mp4", i * GROUP, GROUP, source == "camera")
        export(folder)
        encode(folder, "rolling", interrupt=True)
        for i in range(2):
            inspect(folder / f"rolling-{i}.mp4", i * GROUP, GROUP)
        encode(folder, "single", interrupt=True, rolling=False)
        result = subprocess.run([*PROBE, "-show_streams", folder / "single.mp4"],
                                capture_output=True, timeout=15)
        print("Interrupted single MP4 probe exit", result.returncode)
        print("PASS fixture: 1800 ticks, 12 independent chunks, 2 recovered FFmpeg groups")
        if args.kill_test:
            with subprocess.Popen([args.kill_test.resolve(), "synthetic"], cwd=folder,
                                  stdout=subprocess.PIPE, text=True) as proc:
                try:
                    for line in proc.stdout:
                        if line.startswith("Sealed group 1 "):
                            break
                    else:
                        raise RuntimeError("native writer stopped early")
                    proc.kill()
                    check(proc.wait(timeout=10) != 0, "native writer exited before kill")
                finally:
                    if proc.poll() is None:
                        proc.kill()
            for source in ["screen", "camera"]:
                for i in range(2):
                    inspect(folder / "bloom-media-output" / f"{source}-{i}.mp4",
                            i * GROUP, GROUP, source == "camera")
            print("PASS interrupted native writer: two pairs independently decoded")
        print("Device sync still requires attended testing.")


if __name__ == "__main__":
    main()
