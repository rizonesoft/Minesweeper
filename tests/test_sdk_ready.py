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
win_spec = importlib.util.spec_from_file_location("windows_host", ROOT / "tools/windows_host.py")
windows_host = importlib.util.module_from_spec(win_spec)
win_spec.loader.exec_module(windows_host)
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

    def test_a_kit_is_there_once_a_green_build_has_all_its_files(self):
        needs = json.loads((ROOT / "tools/sdk_needs.json").read_text(encoding="utf-8"))
        for name in ("limits", "readme-kit", "site-kit"):
            files = needs[name]["files"]
            for left_out in (None, *files):
                with self.subTest(name, left_out=left_out), mock.patch.object(sdk_ready, "green_build", return_value="a"*40), mock.patch.object(
                        sdk_ready, "at", return_value=lambda path: "" if path == left_out or path not in files else "there") as read:
                    self.assertEqual(sdk_ready.main([name]), left_out is not None)
                    read.assert_called_once_with("a"*40)

    def test_pause_waits_for_both_notifications_in_sdk_section_36(self):
        need = json.loads((ROOT / "tools/sdk_needs.json").read_text(encoding="utf-8"))["pause-events"]
        self.assertTrue(sdk_ready.missing(need, lambda _: "| [ ] | D07 T01 §36 | Window events |"))
        self.assertFalse(sdk_ready.missing(need, lambda _: "| [x] | D07 T01 §36 | Window events |"))

    def test_every_need_has_its_probe(self):
        plan = json.loads((ROOT / "todo/plan.json").read_text(encoding="utf-8"))
        for name in json.loads((ROOT / "tools/sdk_needs.json").read_text(encoding="utf-8")):
            self.assertIn(name, plan["needs"])
            self.assertEqual(plan["probes"][name], ["python3", "tools/sdk_ready.py", name])

    def test_windows_host_resolves_powershell_outside_path(self):
        def which_only(found):
            return lambda name: found.get(name)

        with mock.patch.object(windows_host.shutil, "which", which_only({"powershell.exe": "/bin/powershell.exe"})):
            self.assertEqual(windows_host.powershell(), "/bin/powershell.exe")
        with mock.patch.object(windows_host.shutil, "which", which_only({})), \
                mock.patch.object(windows_host.os.path, "isfile", return_value=True):
            self.assertEqual(windows_host.powershell(), windows_host.WSL_POWERSHELL)
        with mock.patch.object(windows_host.shutil, "which", which_only({"pwsh.exe": "/bin/pwsh.exe"})), \
                mock.patch.object(windows_host.os.path, "isfile", return_value=False):
            self.assertEqual(windows_host.powershell(), "/bin/pwsh.exe")
        with mock.patch.object(windows_host.shutil, "which", which_only({})), \
                mock.patch.object(windows_host.os.path, "isfile", return_value=False):
            self.assertEqual(windows_host.powershell(), "powershell.exe")


if __name__ == "__main__":
    unittest.main()
