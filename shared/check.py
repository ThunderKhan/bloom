"""Offline v1 examples and documentation gate. Python standard library only."""
import copy
import graphlib
import json
from pathlib import Path
import re
import subprocess
import unittest

ROOT = Path(__file__).resolve().parents[1]
EXAMPLE = json.loads((ROOT / "shared/v1.json").read_text(encoding="utf8"))


def require(condition, code):
    if not condition:
        raise ValueError(code)


def validate(x):
    p, s, e = x["project"], x["snapshot"], x["event"]
    require(x["version"] == p["version"] == 1, "Version")
    require(x["clock"] == dict(unit="us", videoHz=30, audioHz=48000,
                               interval="half-open"), "Clock")
    require(x["abi"] == dict(token="u64", invalid=0, view="ptr+size_t",
                             ownership="host", lifetime="call", mutable="exclusive"), "ABI")
    require((e["id"], e["generation"]) == (s["id"], s["generation"]), "Stale")
    require(0 <= s["sealedUs"] <= e["tUs"] <= s["elapsedUs"], "Time")
    tracks = p["tracks"]
    active = [name for name, enabled in p["sources"].items() if enabled]
    require(len({t["id"] for t in tracks}) == len(tracks)
            and [t["kind"] for t in tracks] == active == s["active"]
            and not p["clickOptIn"] and "mix" not in active, "Sources")
    require([t["codec"] for t in tracks] == ["H264", "H264", "PCM16"]
            and tracks[-1]["rate"] == 48000 and tracks[-1]["channels"] == 1, "Format")
    require(set(x["faults"]) == set("InvalidState Permission Unsupported DeviceLost DiskLow Busy InvalidProject Stale Overload Encode".split()), "Faults")
    transitions = {(state, cmd): dest for state, cmd, dest in x["intents"]}
    require(len(transitions) == len(x["intents"]), "Ambiguous")
    state = "Idle"
    for cmd in "Configure Start Started Scene Mark Pause Resume Stop Stop Sealed Edit Save Export CancelExport Close".split():
        state = transitions.get((state, cmd))
        require(state is not None, "State")
    require(state == "Idle" and transitions[("Arming", "Denied")] == "Idle"
            and transitions[("Paused", "Stop")] == "Finalizing", "State")
    a, b = x["F1"], x["F2"]
    require([a[k] for k in ("start", "pause", "resume", "mark", "stop")]
            == [10000000, 12000000, 15000000, 16000000, 19000000], "F1")
    require(a["groups"] == [[0, 2000000], [2000000, 6000000]]
            and a["markUs"] == e["tUs"] == 3000000 and a["frames"] == 180
            and a["samples"] == 288000, "F1")
    require(b["trim"] == [1000000, 5000000] and b["splitUs"] == 2000000
            and b["frames"] == 120, "F2")
    landmarks = [(p["outUs"], p["sourceUs"], p["splitWeight"], p["scale"])
                 for p in b["plans"]]
    require(landmarks == [(1100000, 2100000, .5, 1), (2200000, 3200000, 1, 1.5),
                          (3400000, 4400000, 1, 1)], "F2")


class FakeSource:
    """A test double for injecting valid, late or misrouted callbacks."""
    def __init__(self, example):
        self.snapshot = copy.deepcopy(example["snapshot"])
        self.received = []

    def deliver(self, event):
        s = self.snapshot
        if (s["state"] != "Recording" or event["id"] != s["id"]
                or event["generation"] != s["generation"]):
            return False
        self.received.append(copy.deepcopy(event))
        return True


class Contract(unittest.TestCase):
    def test_double(self):
        fake = FakeSource(EXAMPLE)
        event = EXAMPLE["event"]
        self.assertTrue(fake.deliver(event))
        fake.snapshot["state"] = "Paused"
        self.assertFalse(fake.deliver(event))
        fake.snapshot.update(state="Recording", generation=4)
        self.assertFalse(fake.deliver(event))
        self.assertTrue(fake.deliver(dict(event, generation=4)))
        self.assertEqual([e["generation"] for e in fake.received], [3, 4])

    def test_reference(self):
        validate(EXAMPLE)

    def test_rejections(self):
        for group, key, value, reason in [
            ("project", "version", 2, "Version"), ("event", "generation", 2, "Stale"),
            ("event", "id", 43, "Stale"), ("project", "clickOptIn", True, "Sources"),
            ("F1", "frames", 270, "F1"), ("F2", "plans", [], "F2"),
            ("abi", "lifetime", "session", "ABI"),
        ]:
            with self.subTest(reason=reason, key=key):
                broken = copy.deepcopy(EXAMPLE)
                broken[group][key] = value
                with self.assertRaisesRegex(ValueError, "^" + reason + "$"):
                    validate(broken)

    def test_repository(self):
        def read(path):
            return path.read_text(encoding="utf8")

        docs = ROOT / "docs"
        plan = read(docs / "11_IMPLEMENTATION_PLAN.md")
        ledger = read(ROOT / "STATE.md")
        register = read(docs / "REQUIREMENTS.md")
        graph, paths = {}, []
        for file in sorted((docs / "tickets").glob("T*.md")):
            ticket = file.name[:4]
            self.assertNotIn(ticket, graph)
            body = read(file)
            row, = [r for r in plan.splitlines() if r.startswith('| ') and file.name in r.split('|')[2]]
            self.assertIn(file.name, ledger)
            req = re.search(r"N?FR-\d{3}", body)[0]
            self.assertEqual(req[-3:], ticket[-3:])
            self.assertEqual(register.count(req), 1)
            self.assertIn(file.name, next(r for r in register.splitlines() if req in r))
            name = re.search(r"Own `([^`]+)/`", body)[1]
            self.assertIn(name + "/", row)
            path = Path(name)
            self.assertFalse(any(path == p or path in p.parents or p in path.parents for p in paths))
            paths.append(path)
            deps = set(re.findall(r"\[(T\d{3})\]", row)) - {ticket}
            pre = next(r for r in body.splitlines() if r.startswith("| Prerequisites"))
            self.assertEqual(deps, set(re.findall(r"\[(T\d{3})\]", pre)))
            graph[ticket] = deps
        self.assertEqual(set(graphlib.TopologicalSorter(graph).static_order()), set(graph))
        reachable = set()
        pending = ["T025"]
        while pending:
            item = pending.pop()
            if item not in reachable:
                reachable.add(item)
                pending.extend(graph[item])
        self.assertEqual(reachable, set(graph))
        self.assertEqual(len(graph), len(re.findall(r"^\| N?FR-\d{3} ", register, re.M)))
        for file in [*ROOT.glob("*.md"), *docs.rglob("*.md")]:
            for url in re.findall(r"\]\(([^)]+)\)", read(file)):
                if url.startswith(("https://", "http://")):
                    continue
                target, _, anchor = url.partition("#")
                dest = file.parent / target if target else file
                self.assertTrue(dest.exists(), f"{file.name} -> {url}")
                if anchor:
                    headings = [re.sub(r"[^\w -]", "", h.strip("# ").lower()).replace(" ", "-")
                                for h in read(dest).splitlines() if h.startswith("#")]
                    self.assertIn(anchor, headings, url)
        tree = subprocess.check_output(["git", "rev-parse", "HEAD:.agents"], cwd=ROOT, text=True)
        self.assertEqual(tree.strip(), "3d3ef0ac35cb4d0e0804765c8869a7c1f007155d")


if __name__ == "__main__":
    unittest.main(verbosity=2)
