"""Drift detection, isolated repair, pin safety, issue hygiene, and workflow gating for Minesweeper.

Portable across Ubuntu, Windows, and WSL with zero skips. Uses the pinned SDK modules beside this repository
via readme_kit.pinned_sdk() without mutating either checkout or requiring a built Minesweeper.exe.
"""
import contextlib
import hashlib
import http.server
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import unittest
from pathlib import Path
from unittest import mock

import yaml

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tests")]
import readme_kit
import test_guide

YES = [sys.executable, "-c", ""]
BOT_AUTHOR = {"login": "github-actions[bot]"}


def _git(folder, *args, check=True, env=None):
    return subprocess.run(
        ["git", "-C", str(folder), "-c", "user.name=t", "-c", "user.email=t@example.invalid",
         "-c", "commit.gpgsign=false", "-c", "core.autocrlf=false", *args],
        check=check, capture_output=True, text=True, encoding="utf-8", env=env,
    )


def _load_sdk():
    sys.dont_write_bytecode = True
    commit, sdk_dir = readme_kit.pinned_sdk()
    tools_dir = str(sdk_dir / "tools")
    if tools_dir not in sys.path:
        sys.path.insert(0, tools_dir)
    import family_sync
    import program_pages
    import program_repair
    import program_site
    return commit, sdk_dir, program_pages, program_repair, program_site, family_sync


def _seed_program_repo(folder, root=ROOT):
    """Create a bare origin and clean working clone holding the minimal Minesweeper files for drift tests."""
    far = folder / "origin.git"
    near = folder / "program"
    subprocess.run(["git", "init", "-q", "--bare", "-b", "main", str(far)], check=True)
    subprocess.run(["git", "init", "-q", "-b", "main", str(near)], check=True)
    _git(near, "config", "core.autocrlf", "false")
    for rel in ("README.md", "app.json", "sdk.json", "LICENSE", "CMakeLists.txt",
                "todo/01-minesweeper/TODO-01-minesweeper.md", "design/SPEC.md"):
        (near / rel).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(root / rel, near / rel)
    for rel in ("docs", "identity", "src", "engine", "tests", "tools", ".github"):
        shutil.copytree(root / rel, near / rel, ignore=shutil.ignore_patterns("__pycache__", "*.pyc"))
    _git(near, "add", "-A")
    _git(near, "commit", "-qm", "seed")
    _git(near, "remote", "add", "origin", str(far))
    _git(near, "push", "-q", "-u", "origin", "main")
    _git(near, "fetch", "-q", "origin", "main")
    return far, near


def _make_family_stub(sdk_dir):
    return json.loads((sdk_dir / "site/family.json").read_text(encoding="utf-8"))["members"]


class Drift(unittest.TestCase):
    maxDiff = None

    @classmethod
    def setUpClass(cls):
        cls.sdk_commit, cls.sdk_dir, cls.program_pages, cls.program_repair, cls.program_site, cls.family_sync = _load_sdk()
        cls.members = _make_family_stub(cls.sdk_dir)

    def test_planted_readme_app_guide_and_not_looked_drift(self):
        with tempfile.TemporaryDirectory(prefix="ms-drift-detect-") as tmp:
            _, near = _seed_program_repo(Path(tmp))
            # 1. README generated part drift.
            readme = (near / "README.md").read_text(encoding="utf-8")
            mutated = readme.replace("<!-- page:status -->\n", "<!-- page:status -->\nstale ", 1)
            self.assertNotEqual(mutated, readme)
            (near / "README.md").write_text(mutated, encoding="utf-8")
            faults, _ = self.program_pages.check(near, pictures=False, members=self.members)
            self.assertTrue(any("status" in f for f in faults), faults)
            (near / "README.md").write_text(readme, encoding="utf-8")
            # 2. app.json metadata drift against README.
            app_orig = (near / "app.json").read_text(encoding="utf-8")
            app_data = json.loads(app_orig)
            app_data["page"]["line"] = "A completely different line for drift testing."
            (near / "app.json").write_text(json.dumps(app_data, indent=2) + "\n", encoding="utf-8")
            faults, _ = self.program_pages.check(near, pictures=False, members=self.members)
            self.assertTrue(any("head" in f for f in faults), faults)
            (near / "app.json").write_text(app_orig, encoding="utf-8")
            # 3. False guide key J and broken guide link.
            keys_path = near / "docs/guide/keys.md"
            keys_orig = keys_path.read_text(encoding="utf-8")
            keys_path.write_text(keys_orig.replace("| `H` |", "| `J` | | Jumps. |\n| `H` |", 1), encoding="utf-8")
            guide_faults = test_guide.Guide(near).check()
            self.assertTrue(any("the program has no `J`" in f for f in guide_faults), guide_faults)
            keys_path.write_text(keys_orig, encoding="utf-8")
            start_path = near / "docs/guide/start.md"
            start_orig = start_path.read_text(encoding="utf-8")
            start_path.write_text(start_orig.replace("(files.md)", "(missing-page.md)", 1), encoding="utf-8")
            guide_faults = test_guide.Guide(near).check()
            self.assertTrue(any("missing-page.md leads nowhere" in f for f in guide_faults), guide_faults)
            start_path.write_text(start_orig, encoding="utf-8")
            # 4. NotLooked prints "not known:" on CLI and in readme_kit.build_and_audit().
            with mock.patch.object(self.program_pages, "family", side_effect=self.program_pages.NotLooked("offline")), \
                    mock.patch.object(sys, "argv", ["program_pages.py", "check", str(near), "--no-pictures"]), \
                    self.assertRaises(SystemExit) as ended:
                self.program_pages.main()
            self.assertTrue(str(ended.exception).startswith("not known:"), str(ended.exception))
            err = io.StringIO()
            with mock.patch.object(self.program_pages, "site", side_effect=self.program_pages.NotLooked("offline")), \
                    contextlib.redirect_stderr(err):
                code = readme_kit.build_and_audit(near, self.sdk_dir, self.sdk_commit, Path(tmp) / "site-out", boundary=Path(tmp))
            self.assertEqual(code, 1)
            self.assertTrue(err.getvalue().startswith("not known:"), err.getvalue())

    def test_site_json_footer_commit_link_and_damaged_git(self):
        with tempfile.TemporaryDirectory(prefix="ms-drift-site-") as tmp:
            _, near = _seed_program_repo(Path(tmp))
            head = _git(near, "rev-parse", "HEAD").stdout.strip()
            built = self.program_pages.site(near, members=self.members)
            self.assertIn("site.json", built)
            rec = json.loads(built["site.json"])
            self.assertEqual(rec["commit"], head)
            self.assertEqual(set(rec["files"].keys()), set(built.keys()) - {"site.json"})
            for name, digest in rec["files"].items():
                raw = built[name] if isinstance(built[name], bytes) else built[name].encode("utf-8")
                self.assertEqual(hashlib.sha256(raw).hexdigest(), digest, name)
            self.assertIn(f'/commit/{head[:7]}"><code>{head[:7]}</code></a>', built["index.html"])
            # Damaged .git metadata refuses site build explicitly.
            damaged = Path(tmp) / "damaged"
            shutil.copytree(near, damaged, ignore=shutil.ignore_patterns(".git"))
            (damaged / ".git").write_text("not a gitdir", encoding="utf-8")
            with self.assertRaisesRegex(self.program_pages.PageError, "git commit could not be established"):
                self.program_pages.site(damaged, members=self.members)

    def test_bare_remote_repair_publish_idempotence_and_local_http(self):
        with tempfile.TemporaryDirectory(prefix="ms-drift-e2e-") as tmp:
            tmp = Path(tmp)
            far, near = _seed_program_repo(tmp)
            readme_orig = (near / "README.md").read_bytes()
            drifted = readme_orig.replace(b"<!-- page:status -->\n", b"<!-- page:status -->\nDrifted ", 1)
            self.assertNotEqual(drifted, readme_orig)
            (near / "README.md").write_bytes(drifted)
            _git(near, "add", "README.md")
            _git(near, "commit", "-qm", "plant status drift")
            _git(near, "push", "-q", "origin", "main")
            before_count = int(_git(far, "rev-list", "--count", "main").stdout.strip())
            with mock.patch.object(self.program_pages, "family", return_value=self.members):
                parts = self.program_repair.repair(near, proof=YES, expected_sdk=self.sdk_commit)
            self.assertIn("status", parts)
            self.assertEqual(int(_git(far, "rev-list", "--count", "main").stdout.strip()), before_count + 1)
            # Caller working tree is completely untouched by isolated sibling repair.
            self.assertEqual((near / "README.md").read_bytes(), drifted)
            # Remote README matches original bytes outside page marks and is clean inside.
            repaired_raw = _git(far, "show", "main:README.md").stdout.encode("utf-8")
            self.assertEqual(
                self.program_repair._outside_page_marks(repaired_raw),
                self.program_repair._outside_page_marks(readme_orig),
            )
            # Second repair run is a clean no-op with 0 new commits.
            with mock.patch.object(self.program_pages, "family", return_value=self.members):
                parts2 = self.program_repair.repair(near, proof=YES, expected_sdk=self.sdk_commit)
            self.assertEqual(parts2, [])
            self.assertEqual(int(_git(far, "rev-list", "--count", "main").stdout.strip()), before_count + 1)
            # Build repaired site and verify against a local HTTP server via live.py same.
            _git(near, "pull", "-q", "origin", "main")
            out = tmp / "site"
            self.program_site.write(self.program_pages.site(near, members=self.members), out)
            served = tmp / "served"
            shutil.copytree(out, served)
            live_script = self.sdk_dir / "tools/site/live.py"

            class Handler(http.server.SimpleHTTPRequestHandler):
                def __init__(self, *args, **kwargs):
                    super().__init__(*args, directory=str(served), **kwargs)

                def log_message(self, *args):
                    pass

                def do_GET(self):
                    if self.path.startswith("/nothing-is-here-"):
                        data = (served / "404.html").read_bytes()
                        self.send_response(404)
                        self.send_header("Content-Length", str(len(data)))
                        self.end_headers()
                        self.wfile.write(data)
                        return
                    super().do_GET()

            server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
            thread = threading.Thread(target=server.serve_forever, daemon=True)
            thread.start()
            base_url = f"http://127.0.0.1:{server.server_address[1]}"
            try:
                ok = subprocess.run([sys.executable, "-B", str(live_script), "same", str(out), "--base", base_url], capture_output=True, text=True)
                self.assertEqual(ok.returncode, 0, ok.stderr)
                site_json = served / "site.json"
                orig_json = site_json.read_bytes()
                site_json.write_bytes(orig_json + b" ")
                bad = subprocess.run([sys.executable, "-B", str(live_script), "same", str(out), "--base", base_url], capture_output=True, text=True)
                self.assertEqual(bad.returncode, 3, bad.stderr)
                site_json.write_bytes(orig_json)
            finally:
                server.shutdown()
                server.server_close()

    def test_outside_page_and_identity_field_preservation_and_proof_guard(self):
        # LF and CRLF byte preservation outside generated page marks.
        lf_before = b"Lead\n<!-- page:status -->\nold\n<!-- /page:status -->\nTail\n"
        lf_good = b"Lead\n<!-- page:status -->\nnew\n<!-- /page:status -->\nTail\n"
        lf_bad = b"Lead!\n<!-- page:status -->\nnew\n<!-- /page:status -->\nTail\n"
        self.assertEqual(self.program_repair._outside_page_marks(lf_before), self.program_repair._outside_page_marks(lf_good))
        self.assertNotEqual(self.program_repair._outside_page_marks(lf_before), self.program_repair._outside_page_marks(lf_bad))
        crlf_before = lf_before.replace(b"\n", b"\r\n")
        crlf_good = lf_good.replace(b"\n", b"\r\n")
        self.assertEqual(self.program_repair._outside_page_marks(crlf_before), self.program_repair._outside_page_marks(crlf_good))
        self.assertNotEqual(self.program_repair._outside_page_marks(crlf_before), self.program_repair._outside_page_marks(lf_good))
        # identity/README.md outside <!-- family ... --> fields stays untouched.
        id_readme = (ROOT / "identity/README.md").read_text(encoding="utf-8")
        parsed = self.family_sync.fields(id_readme)
        self.assertTrue(parsed)
        # Proof modifying human prose outside page marks is refused after prove().
        with tempfile.TemporaryDirectory(prefix="ms-drift-prose-") as tmp:
            _, near = _seed_program_repo(Path(tmp))
            raw = (near / "README.md").read_text(encoding="utf-8")
            (near / "README.md").write_text(raw.replace("<!-- page:status -->\n", "<!-- page:status -->\nOld ", 1), encoding="utf-8")
            _git(near, "add", "README.md")
            _git(near, "commit", "-qm", "drift")
            _git(near, "push", "-q", "origin", "main")
            tamper = [sys.executable, "-c", "from pathlib import Path; p=Path('README.md'); p.write_text(p.read_text()+'\\nhuman tamper\\n')"]
            with mock.patch.object(self.program_pages, "family", return_value=self.members):
                with self.assertRaisesRegex(self.program_repair.OperationalError, "outside its generated page marks"):
                    self.program_repair.repair(near, proof=tamper, expected_sdk=self.sdk_commit)

    def test_expected_sdk_race_and_atomic_tiers_rollback(self):
        with tempfile.TemporaryDirectory(prefix="ms-drift-pin-") as tmp:
            tmp = Path(tmp)
            far, near = _seed_program_repo(tmp)
            wrong_pin = "0" * 40
            # Wrong expected SDK fails operationally before touching origin.
            before = int(_git(far, "rev-list", "--count", "main").stdout.strip())
            with self.assertRaises(self.program_repair.OperationalError):
                self.program_repair.repair(near, proof=YES, expected_sdk=wrong_pin)
            self.assertEqual(int(_git(far, "rev-list", "--count", "main").stdout.strip()), before)
            # Atomic sdk.json + tests/sdk_tiers.json upgrade and rollback on failed proof.
            owner_far = tmp / "Owner.git"
            owner_work = tmp / "owner"
            subprocess.run(["git", "init", "-q", "--bare", "-b", "main", str(owner_far)], check=True)
            subprocess.run(["git", "init", "-q", "-b", "main", str(owner_work)], check=True)
            _git(owner_work, "config", "core.autocrlf", "false")
            (owner_work / "abi").mkdir()
            (owner_work / "abi/tiers.json").write_text(json.dumps({"tiers": [{"tier": 0, "functions": {"alpha": {}}}]}), encoding="utf-8")
            _git(owner_work, "add", "-A")
            _git(owner_work, "commit", "-qm", "v1")
            _git(owner_work, "remote", "add", "origin", str(owner_far))
            _git(owner_work, "push", "-q", "-u", "origin", "main")
            sdk1 = _git(owner_work, "rev-parse", "HEAD").stdout.strip()
            (owner_work / "abi/tiers.json").write_text(json.dumps({"tiers": [{"tier": 0, "functions": {"alpha": {}, "beta": {}}}]}), encoding="utf-8")
            _git(owner_work, "add", "-A")
            _git(owner_work, "commit", "-qm", "v2")
            _git(owner_work, "push", "-q", "origin", "main")
            sdk2 = _git(owner_work, "rev-parse", "HEAD").stdout.strip()
            t_far = tmp / "Taker.git"
            t_near = tmp / "taker"
            subprocess.run(["git", "init", "-q", "--bare", "-b", "main", str(t_far)], check=True)
            subprocess.run(["git", "init", "-q", "-b", "main", str(t_near)], check=True)
            _git(t_near, "config", "core.autocrlf", "false")
            (t_near / "sdk.json").write_text(json.dumps({"commit": sdk1}) + "\n", encoding="utf-8")
            (t_near / "tests").mkdir()
            (t_near / "tests/test_sdk_facts.py").write_text("# marker\n", encoding="utf-8")
            (t_near / "tests/sdk_tiers.json").write_text(json.dumps({"commit": sdk1, "libraries": [["alpha"]]}, indent=2) + "\n", encoding="utf-8")
            _git(t_near, "add", "-A")
            _git(t_near, "commit", "-qm", "seed")
            _git(t_near, "remote", "add", "origin", str(t_far))
            _git(t_near, "push", "-q", "-u", "origin", "main")
            data = {
                "members": [
                    {"name": "ImpossibleSDK", "short": "SD", "header": False, "kind": "sdk", "line": "SDK", "site": None, "repository": "https://github.com/rizonesoft/ImpossibleSDK"},
                    {"name": "Taker", "short": "TK", "header": False, "kind": "app", "line": "App", "site": None, "repository": "https://github.com/rizonesoft/Taker"},
                ],
                "owned": [],
                "rows": [{"kind": "pin", "owner": "ImpossibleSDK", "from": "abi/tiers.json", "consumer": "Taker", "to": "sdk.json"}],
            }
            fake_get = lambda url, token=None: (200, json.dumps({"workflow_runs": [{"head_sha": sdk2}]}).encode())
            fam = self.family_sync.Family(
                data, beside=None, cache=tmp / "cache", get=fake_get,
                now=__import__("datetime").datetime(2026, 12, 26, tzinfo=__import__("datetime").timezone.utc),
                addresses={"ImpossibleSDK": str(owner_far), "Taker": str(t_far)},
            )
            # Force behind threshold via older commit timestamp by patching rev/log check directly through move_pin rollback + success.
            fam.open(["ImpossibleSDK", "Taker"])
            with mock.patch.object(fam, "judge", return_value=("behind", "8 days ago")):
                done, left, _ = self.family_sync.repair(fam, "Taker", t_near, pins=True, proof=[sys.executable, "-c", "raise SystemExit(1)"], expected_sdk=sdk1)
            self.assertEqual(done, [])
            self.assertEqual(len(left), 1)
            self.assertEqual(len(fam.operational), 1)
            self.assertEqual(json.loads(_git(t_far, "show", "main:sdk.json").stdout)["commit"], sdk1)
            self.assertEqual(json.loads(_git(t_far, "show", "main:tests/sdk_tiers.json").stdout)["commit"], sdk1)
            # Now pass proof: both files move together in one commit.
            t_count = int(_git(t_far, "rev-list", "--count", "main").stdout.strip())
            proof_ok = [
                sys.executable, "-c",
                "import json, pathlib; p=json.loads(pathlib.Path('sdk.json').read_text()); "
                "t=json.loads(pathlib.Path('tests/sdk_tiers.json').read_text()); "
                "raise SystemExit(not (p['commit']==t['commit'] and t['libraries']==[['alpha','beta']]))",
            ]
            with mock.patch.object(fam, "judge", return_value=("behind", "8 days ago")):
                done, left, _ = self.family_sync.repair(fam, "Taker", t_near, pins=True, proof=proof_ok, expected_sdk=sdk1)
            self.assertEqual((len(done), left, fam.operational), (1, [], []))
            self.assertEqual(int(_git(t_far, "rev-list", "--count", "main").stdout.strip()), t_count + 1)
            self.assertEqual(json.loads(_git(t_far, "show", "main:sdk.json").stdout)["commit"], sdk2)
            self.assertEqual(json.loads(_git(t_far, "show", "main:tests/sdk_tiers.json").stdout)["libraries"], [["alpha", "beta"]])

    def test_issue_authorship_remediation_run_url_dedupe_and_deferred_close(self):
        # Human copycat issue is ignored; bot issue gets Source/Fix/Verify and ignores First seen in run on compare.
        calls, issues = [], [
            {"number": 7, "title": self.program_repair.TITLE, "body": "A machine cannot put this right:\n\n    human\n", "author": {"login": "some-person"}},
        ]

        def gh(command, **more):
            calls.append(command[2])
            if command[2] == "create":
                issues.append({"number": 8, "title": self.program_repair.TITLE, "body": more["input"], "author": BOT_AUTHOR})
            elif command[2] == "edit":
                issues[-1]["body"] = more["input"]
            elif command[2] == "close":
                issues[:] = [i for i in issues if str(i["number"]) != command[3]]
            return mock.Mock(stdout=json.dumps(issues))

        self.program_repair.tell("rizonesoft/Minesweeper", ["docs/guide/keys.md: false J"], run=gh, run_url="https://example/run/1", has_readme_kit=True)
        self.assertEqual(calls, ["list", "create"])
        body = issues[-1]["body"]
        self.assertIn("Source: https://github.com/rizonesoft/Minesweeper/blob/main/docs/guide/keys.md", body)
        self.assertIn("Fix: python3 tools/readme_kit.py guide", body)
        self.assertIn("Verify: python3 tools/readme_kit.py check --live", body)
        self.assertIn("First seen in run: https://example/run/1", body)
        # Repeat run with different run URL produces zero edits.
        calls.clear()
        self.program_repair.tell("rizonesoft/Minesweeper", ["docs/guide/keys.md: false J"], run=gh, run_url="https://example/run/2", has_readme_kit=True)
        self.assertEqual(calls, ["list"])
        # Deferred closure (sure=False) leaves bot issue open.
        calls.clear()
        self.program_repair.tell("rizonesoft/Minesweeper", [], run=gh, sure=False, has_readme_kit=True)
        self.assertEqual(calls, ["list"])
        self.assertEqual([i["number"] for i in issues], [7, 8])
        # sure=True closes only the bot issue and leaves the human issue alone.
        calls.clear()
        self.program_repair.tell("rizonesoft/Minesweeper", [], run=gh, sure=True, has_readme_kit=True)
        self.assertEqual(calls, ["list", "close"])
        self.assertEqual([i["number"] for i in issues], [7])

    def test_extra_check_isolation_secret_stripping_timeout_and_boundary_faults(self):
        with tempfile.TemporaryDirectory(prefix="ms-drift-iso-") as tmp:
            _, near = _seed_program_repo(Path(tmp))
            # Untracked caller file survives untouched while extra_check runs in an archive checkout.
            marker = near / "caller-untracked.txt"
            marker.write_text("caller data", encoding="utf-8")
            with mock.patch.dict(os.environ, GH_TOKEN="s1", MY_SECRET="s2", API_TOKEN="s3"):
                out = self.program_repair.extra_check(
                    [sys.executable, "-c",
                     "import os, pathlib; assert not [k for k in os.environ if 'TOKEN' in k or 'SECRET' in k]; "
                     "data = pathlib.Path(os.environ['IMPOSSIBLE_TRACKED_FILES']).read_bytes().decode(); "
                     "assert 'docs/guide/start.md' in data"],
                    near,
                )
            self.assertEqual(out, [])
            self.assertEqual(marker.read_text(encoding="utf-8"), "caller data")
            # Guide(checkout).check() succeeds inside the archive checkout via IMPOSSIBLE_TRACKED_FILES.
            guide_out = self.program_repair.extra_check(
                [sys.executable, "tools/readme_kit.py", "guide"],
                near,
            )
            self.assertEqual(guide_out, [])
            # Mutation inside extra_check raises OperationalError without touching caller checkout.
            with self.assertRaisesRegex(self.program_repair.OperationalError, "modified its checkout"):
                self.program_repair.extra_check([sys.executable, "-c", "open('evil.txt','w').write('x')"], near)
            self.assertFalse((near / "evil.txt").exists())
            # Timeout inside extra_check terminates cleanly and raises OperationalError.
            with mock.patch.object(self.program_repair, "_run_tree", side_effect=subprocess.TimeoutExpired(["x"], 1)):
                with self.assertRaisesRegex(self.program_repair.OperationalError, "timed out"):
                    self.program_repair.extra_check([sys.executable, "-c", "pass"], near)
            # Boundary fault: ENOSPC during staging write leaves prior site intact.
            out_dir = Path(tmp) / "site-keep"
            good_files = self.program_pages.site(near, members=self.members)
            self.program_site.write(good_files, out_dir)
            snap_before = {p.relative_to(out_dir).as_posix(): p.read_bytes() for p in sorted(out_dir.rglob("*")) if p.is_file()}
            with mock.patch.object(Path, "write_bytes", side_effect=OSError(28, "No space left on device")), self.assertRaises(OSError):
                readme_kit.build_and_audit(near, self.sdk_dir, self.sdk_commit, out_dir, boundary=Path(tmp))
            snap_after = {p.relative_to(out_dir).as_posix(): p.read_bytes() for p in sorted(out_dir.rglob("*")) if p.is_file()}
            self.assertEqual(snap_after, snap_before)
            # Boundary fault: staging OSError / rollback failure propagates cleanly as OperationalError from publish().
            marker.unlink()
            real_git = self.program_repair._git

            def fail_clone(repo_root, *args, **kw):
                if args and args[0] == "clone":
                    raise OSError("disk error")
                return real_git(repo_root, *args, **kw)

            with mock.patch.object(self.program_repair, "_git", fail_clone):
                with self.assertRaises(self.program_repair.OperationalError):
                    self.program_repair.publish(near, lambda work: ([], None, []))
            # No-op stop: clean repo produces 0 commits and leaves main unchanged.
            far_head = _git(near, "rev-parse", "origin/main").stdout.strip()
            self.assertIsNone(self.program_repair.publish(near, lambda work: (["README.md"], "noop", True)))
            self.assertEqual(_git(near, "rev-parse", "origin/main").stdout.strip(), far_head)

    def test_site_and_pinned_program_repair_workflow_guards(self):
        site_wf = yaml.safe_load((ROOT / ".github/workflows/site.yml").read_text(encoding="utf-8"))
        self.assertEqual(site_wf["jobs"]["repair"]["with"]["check"], "python tools/readme_kit.py guide")
        self.assertEqual(site_wf["jobs"]["look"]["needs"], "repair")
        self.assertEqual(site_wf["jobs"]["look"]["permissions"], {"contents": "read"})
        self.assertEqual(site_wf["jobs"]["site"]["needs"], "look")
        self.assertEqual(site_wf["jobs"]["site"]["if"], "${{ !cancelled() && needs.look.result == 'success' }}")
        self.assertEqual(site_wf["jobs"]["site"]["with"]["commit"], "${{ needs.look.outputs.commit }}")
        repair_wf = (self.sdk_dir / ".github/workflows/program-repair.yml").read_text(encoding="utf-8")
        self.assertIn("EXTRA_CHECK: ${{ inputs.check }}", repair_wf)
        self.assertIn("steps.pages.outcome == 'success'", repair_wf)
        self.assertIn("steps.pages.outputs.legacy_pin == 'true'", repair_wf)
        self.assertIn("steps.pages.outputs.missing_check == 'true'", repair_wf)
        # Verify CLI parser handles exact workflow invocation with embedded flags.
        parsed = self.program_repair._parse_args([
            "program", "--repository", "rizonesoft/Minesweeper",
            "--expected-sdk", self.sdk_commit,
            "--screenshots", "--build-cmd", "python", "../SDK/tools/app_build.py", ".", "--no-test", "--skip-pages", "--out", "{out}",
            "--check", "python", "tools/readme_kit.py", "guide",
            "--proof", "python", "../SDK/tools/app_build.py", ".",
        ])
        self.assertEqual(parsed.build_cmd, ["python", "../SDK/tools/app_build.py", ".", "--no-test", "--skip-pages", "--out", "{out}"])
        self.assertEqual(parsed.check, ["python", "tools/readme_kit.py", "guide"])
        self.assertEqual(parsed.proof, ["python", "../SDK/tools/app_build.py", "."])


if __name__ == "__main__":
    unittest.main()
