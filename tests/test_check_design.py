"""The comparison itself, without a browser: tests/ has to run where Playwright is not installed."""
import copy
import importlib.util
import json
import unittest
from pathlib import Path

try:
    import numpy as np
except ImportError:
    np = None

ROOT = Path(__file__).resolve().parents[1]


def module():
    spec = importlib.util.spec_from_file_location("check_design", ROOT / "design/check_design.py")
    made = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(made)
    return made


@unittest.skipUnless(np is not None and importlib.util.find_spec("PIL"), "needs NumPy and Pillow")
class Compare(unittest.TestCase):
    def setUp(self):
        self.check = module()
        self.layouts = json.loads(self.check.LAYOUT.read_text(encoding="utf-8"))

    def test_curved_edges_and_fill(self):
        layout = {"items": [{"name": "button", "box": [0, 0, 44, 44], "radius": 22}]}
        frame = np.zeros((44, 44, 3), dtype=np.uint8)
        free = self.check.away_from_ink(layout, frame.shape, (0, 0))
        self.assertFalse(free[6, 6])  # On the arc, far from the rectangular edges.
        self.assertTrue(free[1, 1])  # Background outside the arc.
        self.assertTrue(free[22, 22])
        for y, x in [(1, 1), (22, 22)]:
            changed = frame.copy()
            changed[y:y+2, x:x+2] = 3
            self.assertIn("fill", self.check.compare_frame(frame, changed, layout, (0, 0)))

    def test_every_state_has_both_frames(self):
        self.assertEqual({p.stem for p in self.check.FRAMES.glob("*.png")}, {f"{s}-{t}" for s in self.layouts for t in ("dark", "light")})

    def test_planted_faults_are_refused(self):
        state = next(iter(self.layouts))
        frames = {f"{state}-{t}": np.asarray(self.check.Image.open(self.check.FRAMES / f"{state}-{t}.png").convert("RGB")) for t in ("dark", "light")}
        self.assertEqual(list(self.check.controls(frames, {state: self.layouts[state]})), [])
        for frame in frames.values():
            self.assertIsNone(self.check.compare_frame(frame, frame, self.layouts[state]))
            self.assertIn("is ", self.check.compare_frame(frame, frame[:, :-1], self.layouts[state]))

    def test_every_property_of_an_element_counts(self):
        want = next(iter(self.layouts.values()))
        self.assertIsNone(self.check.compare_layout(want, copy.deepcopy(want)))
        at = next(i for i, item in enumerate(want["items"]) if item.get("text"))
        for what, value in (("box", [0, 0, 1, 1]), ("type", [99, 400]), ("radius", 99), ("ink", ["red", "red"]), ("fill", ["red", "red"]), ("text", "planted")):
            with self.subTest(what):
                got = copy.deepcopy(want)
                got["items"][at][what] = value
                self.assertIsNotNone(self.check.compare_layout(want, got))
        extra = copy.deepcopy(want)
        extra["items"].append({"name": "planted", "box": [0, 0, 1, 1]})
        self.assertIn("not in the design", self.check.compare_layout(want, extra))


if __name__ == "__main__":
    unittest.main()
