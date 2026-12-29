"""Independent synthetic readback. Requires FFmpeg 9.1 on PATH."""
import json
import re
from pathlib import Path
from array import array
import subprocess
import wave


def read(path):
    return json.loads(path.read_bytes())


def rows(path):
    data = path.read_bytes()
    assert not data or data.endswith(b"\n")
    return [json.loads(line) for line in data.splitlines()]


def verify(root, windows):
    project = read(root / "project.json")
    assert re.fullmatch(r"[a-fA-F0-9]{8}(?:-[a-fA-F0-9]{4}){3}-[a-fA-F0-9]{12}",
                        project["projectId"])
    assert project["sources"] == dict(screen=True, camera=True, mic=True, mix=True)
    assert [t["id"] for t in project["tracks"]] == [1, 2, 3, 4]
    commits = rows(root / "commits.jsonl")
    assert len(commits) == len(windows)
    for seq, (row, (start, end, v0, v1, a0, a1)) in enumerate(zip(commits, windows)):
        folder = root / "groups" / str(seq)
        files = ["screen.mp4", "camera.mp4", "mic.wav", "mix.wav"]
        assert sorted(p.name for p in folder.iterdir()) == sorted(files + ["events.jsonl"])
        events = folder / "events.jsonl"
        assert row == dict(seq=seq, startUs=start, endUs=end,
                           files=[dict(trackId=i, bytes=(folder / name).stat().st_size)
                                  for i, name in enumerate(files, 1)],
                           eventBytes=events.stat().st_size)
        assert rows(events) == [
            [dict(tUs=0, order=0, kind="scene", payload="bubble")],
            [dict(tUs=start, order=0, kind="scene", payload="split"),
             dict(tUs=start, order=1, kind="focus", payload=[.25, .5]),
             dict(tUs=start + 1, order=0, kind="scene", payload="presenter")],
            [],
        ][seq]
        for camera, name in enumerate(files[:2]):
            source = folder / name
            stream, = json.loads(subprocess.check_output([
                "ffprobe", "-v", "error", "-show_streams", "-of", "json", source]))["streams"]
            assert stream["codec_name"] == "h264"
            assert float(stream["start_time"]) == 0
            assert abs(float(stream["duration"]) - (v1 - v0) / 30) < .001
            pixels = subprocess.check_output([
                "ffmpeg", "-nostdin", "-v", "error", "-xerror", "-i", source,
                "-vf", "crop=2:2:0:0,extractplanes=y", "-fps_mode", "passthrough",
                "-f", "rawvideo", "-"])
            assert len(pixels) == (v1 - v0) * 4
            assert all(abs(p - (180 if (n + camera) % 2 else 40)) < 12
                       for n, p in enumerate(pixels[::4], v0))
        for channels, name in enumerate(files[2:], 1):
            with wave.open(str(folder / name)) as wav:
                assert wav.getparams()[:4] == (channels, 2, 48000, a1 - a0)
                actual = array("h", wav.readframes(a1 - a0))
                assert actual == array("h", (s for n in range(a0, a1)
                                             for s in ([-(n % 1000), n % 1000]
                                                       if channels == 2 else [n % 1000])))


cases = Path("cases")
verify(cases / "full.bloom", [(0, 5000000, 0, 150, 0, 240000),
                              (5000000, 5100001, 150, 154, 240000, 244801),
                              (5100001, 5200000, 154, 156, 244801, 249600)])
assert read(cases / "full.bloom/complete.json") == dict(seq=2, durationUs=5200000)
verify(cases / "tiny.bloom", [(0, 1000, 0, 1, 0, 48)])
for failed in cases.glob("fail*.bloom"):
    if rows(failed / "commits.jsonl"):
        verify(failed, [(0, 33000, 0, 1, 0, 1584)])
print("Independent checkpoint decode passed")
