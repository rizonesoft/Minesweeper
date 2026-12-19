import importlib.util
import json
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("sdk_ready", ROOT / "tools/sdk_ready.py")
sdk_ready = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sdk_ready)
NEED = {"sections": ["D05 T01 §2"]}


class SdkReady(unittest.TestCase):
    def test_only_the_stamped_section_meets_the_need(self):
        for plan, held in (("| [x]    | D05 T01 §2  | Scroll view | none | 14 |", 0), ("| [ ]    | D05 T01 §2  | Scroll view | none | 14 |", 1),
                           ("| [x]    | D05 T01 §27 | Title bar | none | 13 |", 1), ("", 1)):
            with self.subTest(plan):
                self.assertEqual(len(sdk_ready.missing(NEED, lambda path: plan)), held)

    def test_a_failed_fetch_is_tried_again(self):
        with tempfile.TemporaryDirectory() as folder:
            mark = Path(folder) / "build/sdk-fetched"
            for answer, marked in ((None, False), ("", True)):
                with mock.patch.object(sdk_ready, "MARK", mark), mock.patch.object(sdk_ready, "git", return_value=answer):
                    sdk_ready.newest()
                self.assertEqual(mark.is_file(), marked)

    def test_key_repeat_needs_a_green_build_with_the_event_field(self):
        with mock.patch.object(sdk_ready, "green_build", return_value="a"*40), mock.patch.object(
                sdk_ready, "at", return_value=lambda path: "bool key_repeat;") as read:
            self.assertFalse(sdk_ready.main(["key-repeat"]))
            read.assert_called_once_with("a"*40)
        for commit in ("", "b"*40):
            with mock.patch.object(sdk_ready, "green_build", return_value=commit), mock.patch.object(
                    sdk_ready, "at", return_value=lambda path: "bool is_double_click;"):
                self.assertTrue(sdk_ready.main(["key-repeat"]))

    def test_requested_events_need_landed_sdk_code_in_the_build(self):
        for landed, ancestor, missing in (([], "", True), (["a"*40], None, True), (["a"*40], "", False)):
            with mock.patch.object(sdk_ready, "landed", return_value=landed), mock.patch.object(
                    sdk_ready, "git", return_value=ancestor) as git:
                self.assertEqual(bool(sdk_ready.request_missing("request-id", "b"*40)), missing)
                if landed:
                    git.assert_called_once_with("merge-base", "--is-ancestor", "a"*40, "b"*40)

    def test_every_need_has_its_probe(self):
        plan = json.loads((ROOT / "todo/plan.json").read_text(encoding="utf-8"))
        for name in json.loads((ROOT / "tools/sdk_needs.json").read_text(encoding="utf-8")):
            self.assertIn(name, plan["needs"])
            self.assertEqual(plan["probes"][name], ["python3", "tools/sdk_ready.py", name])


if __name__ == "__main__":
    unittest.main()
