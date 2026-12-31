"""Verify only the generated six-second F1 recording, without devices."""
import json
import struct
import sys
import wave
from pathlib import Path

TRACKS = ("screen.mp4", "camera.mp4", "mic.wav", "mix.wav")
RATE = 48_000


def require(ok: bool, message: str) -> None:
    if not ok:
        raise ValueError(message)


def record(data: bytes) -> dict:
    def unique(pairs):
        result = {}
        for key, value in pairs:
            require(key not in result, f"Duplicate field {key}")
            result[key] = value
        return result

    value = json.loads(data, object_pairs_hook=unique)
    require(isinstance(value, dict), "Expected a JSON object")
    return value


def check_audio(path: Path, start_us: int, end_us: int) -> None:
    first = start_us * RATE // 1_000_000
    count = (end_us - start_us) * RATE // 1_000_000
    with wave.open(str(path), "rb") as audio:
        require((audio.getnchannels(), audio.getframerate(), audio.getsampwidth())
                == (2, RATE, 2), f"{path}: expected stereo 48 kHz PCM16")
        require(audio.getnframes() == count, f"{path}: incorrect frame count")
        for offset in range(0, count, 4096):
            size = min(4096, count - offset)
            data = audio.readframes(size)
            require(len(data) == size * 4, f"{path}: truncated block at {offset}")
            for index, pair in enumerate(struct.iter_unpack("<hh", data), first + offset):
                # Match test.cpp across both groups, including C++ signed remainder.
                value = index % 997
                expected = (value, value) if path.name == "mic.wav" else (0, -value)
                if pair != expected:
                    raise ValueError(f"{path}: frame {index} expected {expected}, got {pair}")


def verify(root: Path) -> None:
    complete = record((root / "complete.json").read_bytes())
    require(all(type(n) is int for n in complete.values())
            and complete == dict(seq=1, durationUs=6000000), "Incorrect completion marker")
    journal = (root / "commits.jsonl").read_bytes().splitlines()
    require(len(journal) == 2, "Expected two committed groups")
    events = []
    for seq, (start, end) in enumerate(((0, 2000000), (2000000, 6000000))):
        group = root / "groups" / str(seq)
        row = record(journal[seq])
        require(all(type(row.get(k)) is int for k in ("seq", "startUs", "endUs")),
                f"Group {seq}: expected integer sequence and times")
        require((row["seq"], row["startUs"], row["endUs"]) == (seq, start, end),
                f"Group {seq}: incorrect sequence or time range")
        files = []
        for track, name in enumerate(TRACKS, 1):
            size = (group / name).stat().st_size
            require(size > 0, f"Group {seq}: empty {name}")
            files.append(dict(trackId=track, bytes=size))
        require(row["files"] == files and all(type(n) is int for entry in row["files"]
                                              for n in entry.values()),
                f"Group {seq}: track inventory mismatch")
        log = (group / "events.jsonl").read_bytes()
        require(type(row.get("eventBytes")) is int and row["eventBytes"] == len(log),
                f"Group {seq}: event byte count mismatch")
        # F1 has one interval per group. Only a new interval restarts order.
        for order, line in enumerate(log.splitlines()):
            event = record(line)
            require(type(event.get("order")) is int and event["order"] == order,
                    f"Group {seq}: unexpected event order at {order}")
            require(type(event.get("tUs")) is int and start <= event["tUs"] < end,
                    f"Group {seq}: misplaced event")
            events.append((event["tUs"], event["kind"], event["payload"]))
        for name in ("mic.wav", "mix.wav"):
            check_audio(group / name, start, end)
    require(events == [
        (0, "scene", "bubble"), (500000, "scene", "presenter"),
        (1000000, "scene", "screen"), (2000000, "scene", "split"),
        (3000000, "focus", [0.5, 0.5]), (4000000, "click", [0.25, 0.25]),
    ], "Unexpected scene or focus history")


if __name__ == "__main__":
    verify(Path(sys.argv[1]) / "F1.bloom")
    print("Verified 2s + 4s groups, 288000 stereo pairs per endpoint, four scenes and focus events")
