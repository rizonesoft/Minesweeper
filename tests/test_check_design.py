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

    def test_polygon_edges_are_no_fill_and_both_sides_of_them_are(self):
        corners = [[.5, 0], [1, .25], [1, .75], [.5, 1], [0, .75], [0, .25]]
        layout = {"items": [{"name": "cell", "box": [4, 4, 40, 48], "radius": 0, "shape": corners}]}
        frame = np.zeros((60, 48, 3), dtype=np.uint8)
        free = self.check.away_from_ink(layout, frame.shape, (0, 0))
        self.assertFalse(free[10, 14])  # On the upper left diagonal, inside the box and off its edges.
        for y, x in ((5, 6), (28, 24)):  # The background in the box's corner, and the middle.
            self.assertTrue(free[y, x])
            changed = frame.copy()
            changed[y:y+2, x:x+2] = 3
            self.assertIn("fill", self.check.compare_frame(frame, changed, layout, (0, 0)))
        # Two pixels and no more, across the upright left edge at x = 4: centres 1.5 away are edge, 2.5 away are fill.
        self.assertEqual([bool(free[28, x]) for x in range(1, 7)], [True, False, False, False, False, True])
        changed = frame.copy()
        for step in range(1, 20):  # Another renderer's smoothing along the whole of both upper diagonals.
            row = 4 + int(step * 12 / 20)
            changed[row, 24 - step] = changed[row, 23 + step] = 30
        self.assertNotIn("fill", self.check.compare_frame(frame, changed, layout, (0, 0)) or "")

    def test_the_knob_of_a_switch_has_an_edge_and_a_fill(self):
        layout = self.layouts["settings"]
        frame = np.asarray(self.check.Image.open(self.check.FRAMES / "settings-dark.png").convert("RGB"))
        free = self.check.away_from_ink(layout, frame.shape)
        knobs = [item["box"] for item in layout["items"] if item["name"] == "knob"]
        self.assertEqual(len(knobs), 4)
        # A square of the board behind the dialog can take a middle away.
        self.assertTrue(any(free[int(y + h / 2), int(x + w / 2)] for x, y, w, h in knobs))
        for x, y, w, h in knobs:
            self.assertFalse(free[int(y + h / 2), int(x)])
        x, y, w, h = map(int, knobs[0])
        away = frame.copy()
        away[y:y + h, x:x + w + 1] = frame[y + h // 2, x - 6]
        self.assertIn("fill", self.check.compare_frame(frame, away, layout))

    def test_every_digit_on_a_hexagon_is_compared(self):
        layout = self.layouts["hexagon-tiles"]
        digits = [item["name"] for item in layout["items"] if item["name"].startswith("Row") and item.get("text")]
        self.assertEqual(len(digits), 16)
        frames = {f"hexagon-tiles-{t}": np.asarray(self.check.Image.open(self.check.FRAMES / f"hexagon-tiles-{t}.png").convert("RGB"))
                  for t in ("dark", "light")}
        for key, frame in frames.items():
            places = {name: (place, ground) for name, place, ground, _ in self.check.inks(frame, layout)}
            self.assertLessEqual(set(digits), set(places), key)
            for name in digits:
                erased = frame.copy()
                place, ground = places[name]
                erased[place] = ground
                self.assertIn("ink", self.check.compare_frame(frame, erased, layout) or "", f"{key}: {name} erased")
        self.assertEqual(list(self.check.controls(frames, {"hexagon-tiles": layout})), [])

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
