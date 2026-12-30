"""Synthetic v1 writer and revision doubles. Never reads user projects."""
import hashlib
import json
from pathlib import Path
import subprocess

root = Path("test.bloom")
root.mkdir()
(root/"project.lock").touch()
metadata = dict(version=1, projectId="c01393fa-0653-4231-8c6b-b1b853de400a",
    createdUtc="2025-01-01T00:00:00Z", canvas=[1920,1080],
    sources=dict(screen=True, camera=False, mic=False, mix=False), clickOptIn=False,
    tracks=[dict(id=1,kind="screen",codec="H264",dimensions=[1920,1080])])
project = root/"project.json"
project.write_text(json.dumps(metadata))
(root/"edit.json").write_text("{")
(root/"edit.json.bak").write_text(json.dumps(dict(version=1,projectId=metadata["projectId"],revision=3)))
journal = root/"commits.jsonl"
rows = []
for seq in range(2):
    folder = root/"groups"/str(seq)
    folder.mkdir(parents=True)
    video = folder/"screen.mp4"
    subprocess.run(["ffmpeg","-loglevel","error","-f","lavfi","-i","color=s=1920x1080:r=30",
                    "-frames:v","150","-c:v","libx264","-preset","ultrafast","-video_track_timescale","15360",video],check=True)
    event = folder/"events.jsonl"
    event.write_bytes(b'{"tUs":0,"order":0,"kind":"scene","payload":"screen"}\n' if seq == 0 else b"")
    rows.append((json.dumps(dict(seq=seq,startUs=5000000*seq,endUs=5000000*(seq+1),
        files=[dict(trackId=1,bytes=video.stat().st_size)],eventBytes=event.stat().st_size))+"\n").encode())
journal.write_bytes(b"".join(rows))
(root/"pending-13s").touch()

def hashes(path):
    return {p.relative_to(path):hashlib.sha256(p.read_bytes()).digest()
            for p in path.rglob("*") if p.is_file()}

def run(expected):
    before = hashes(root)
    subprocess.run(["test.exe",str(expected)],check=True)
    assert before == hashes(root)

run(10)
copy, = Path().glob("Recovered-*.bloom")
assert hashes(copy/"groups") == hashes(root/"groups") and not (copy/"pending-13s").exists()
journal.write_bytes(rows[0]+rows[1][:-1])
run(5)
journal.write_bytes(rows[0]+b" "*65537)
run(-9)
journal.write_bytes(b"".join(rows))
project.write_text(json.dumps(dict(metadata,version=2)))
run(-10)
project.write_text(json.dumps(metadata))
# Remux without changing any packet PTS. Extend only the last sample by 1 s.
extended = Path("extended.mp4")
subprocess.run(["ffmpeg","-loglevel","error","-i",video,"-c","copy","-bsf:v",
                r"setts=duration=if(eq(N\,149)\,DURATION+15360\,DURATION)",extended],check=True)

def packets(path):
    return json.loads(subprocess.check_output(["ffprobe","-loglevel","error","-show_entries",
        "packet=pts,duration","-of","json",path]))["packets"]

expected = packets(video)
assert len(expected) == 150
expected[-1]["duration"] += 15360
assert expected == packets(extended)
original = video.read_bytes()
extended.replace(video)
tail = json.loads(rows[1])
tail["files"][0]["bytes"] = video.stat().st_size
journal.write_bytes(rows[0]+json.dumps(tail).encode()+b"\n")
run(5)
journal.write_bytes(b"".join(rows))
video.write_bytes(bytes(len(original)))
run(5)
first = root/"groups/0/screen.mp4"
first.unlink()
run(0)
first.hardlink_to(video)
run(-11)
assert list(Path().glob("Recovered-*.bloom")) == [copy]
