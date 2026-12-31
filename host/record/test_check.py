"""Negative controls for the six-second recorder verifier. No device access."""
import json
import struct
import tempfile
import unittest
import wave
from pathlib import Path

from check import verify


class RecordingChecks(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.marker = self.root / "complete.json"
        self.marker.write_bytes(b'{"seq":1,"durationUs":6000000}')
        self.rows = []
        self.journal = self.root / "commits.jsonl"
        groups = [
            [(0, "scene", "bubble"), (500000, "scene", "presenter"),
             (1000000, "scene", "screen")],
            [(2000000, "scene", "split"), (3000000, "focus", [0.5, 0.5]),
             (4000000, "click", [0.25, 0.25])],
        ]
        for seq, events in enumerate(groups):
            group = self.root / "groups" / str(seq)
            group.mkdir(parents=True)
            start, end = [(0, 2000000), (2000000, 6000000)][seq]
            for name in ("screen.mp4", "camera.mp4"):
                # This verifier checks video inventory only. CI also runs real encoding.
                (group / name).write_bytes(b"stub")
            for name in ("mic.wav", "mix.wav"):
                cycle = b"".join(struct.pack("<hh", i, i) if name == "mic.wav"
                                 else struct.pack("<hh", 0, -i) for i in range(997))
                with wave.open(str(group / name), "wb") as audio:
                    audio.setparams((2, 2, 48000, 0, "NONE", ""))
                    audio.writeframes((cycle * 290)[start * 192 // 1000:end * 192 // 1000])
            self.log = group / "events.jsonl"
            self.log.write_bytes(b"".join(json.dumps(dict(tUs=t, order=i, kind=k, payload=p))
                                          .encode() + b"\n" for i, (t, k, p) in enumerate(events)))
            tracks = ("screen.mp4", "camera.mp4", "mic.wav", "mix.wav")
            files = [dict(trackId=i, bytes=(group / n).stat().st_size)
                     for i, n in enumerate(tracks, 1)]
            self.rows.append(dict(seq=seq, startUs=start, endUs=end, files=files,
                                  eventBytes=self.log.stat().st_size))
        self.save_journal()

    def save_journal(self):
        self.journal.write_bytes(b"".join(json.dumps(row).encode() + b"\n" for row in self.rows))

    def test_valid(self):
        verify(self.root)

    def test_event_length(self):
        self.rows[1]["eventBytes"] += 1
        self.save_journal()
        with self.assertRaisesRegex(ValueError, "event byte count"):
            verify(self.root)

    def test_same_size_order_change(self):
        self.log.write_bytes(self.log.read_bytes().replace(b'"order": 2', b'"order": 1'))
        with self.assertRaisesRegex(ValueError, "event order"):
            verify(self.root)

    def test_boolean_sequence(self):
        self.marker.write_bytes(b'{"seq":true,"durationUs":6000000}')
        with self.assertRaisesRegex(ValueError, "completion marker"):
            verify(self.root)

    def test_duplicate_key(self):
        self.marker.write_bytes(b'{"seq":0,"seq":1,"durationUs":6000000}')
        with self.assertRaisesRegex(ValueError, "Duplicate"):
            verify(self.root)

    def test_audio_edges(self):
        for name in ("mic.wav", "mix.wav"):
            for index in (0, 95999, 96000, 287999):
                with self.subTest(track=name, frame=index):
                    group = int(index >= 96000)
                    path = self.root / "groups" / str(group) / name
                    original = path.read_bytes()
                    damaged = bytearray(original)
                    # The generated PCM files have a 44-byte header.
                    damaged[44 + 4 * (index - 96000 * group)] ^= 1
                    path.write_bytes(damaged)
                    try:
                        with self.assertRaisesRegex(ValueError, f"frame {index} "):
                            verify(self.root)
                    finally:
                        path.write_bytes(original)


if __name__ == "__main__":
    unittest.main()
