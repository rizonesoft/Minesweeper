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
import shutil
import subprocess
import sys
import tempfile
import threading
import time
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


def _git_bytes(folder, *args):
    return subprocess.run(
        ["git", "-C", str(folder), "-c", "core.autocrlf=false", *args],
        check=True, capture_output=True,
    ).stdout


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
            readme = (near / "README.md").read_bytes()
            mutated = readme.replace(b"<!-- page:status -->\n", b"<!-- page:status -->\nstale ", 1)
            self.assertNotEqual(mutated, readme)
            (near / "README.md").write_bytes(mutated)
            faults, _ = self.program_pages.check(near, pictures=False, members=self.members)
            self.assertTrue(any("status" in f for f in faults), faults)
            (near / "README.md").write_bytes(readme)
            # 2. app.json metadata drift against README.
            app_orig = (near / "app.json").read_text(encoding="utf-8")
            app_data = json.loads(app_orig)
            app_data["page"]["line"] = "A completely different line for drift testing."
            (near / "app.json").write_text(json.dumps(app_data, indent=2) + "\n", encoding="utf-8")
            faults, _ = self.program_pages.check(near, pictures=False, members=self.members)
            self.assertTrue(any("head" in f for f in faults), faults)
            (near / "app.json").write_text(app_orig, encoding="utf-8")
            # 3. False guide key J yields a repo-relative docs/guide/keys.md fault that gets a real Source link in tell().
            keys_path = near / "docs/guide/keys.md"
            keys_orig = keys_path.read_text(encoding="utf-8")
            keys_path.write_text(keys_orig.replace("| `H` |", "| `J` | | Jumps. |\n| `H` |", 1), encoding="utf-8")
            guide_faults = test_guide.Guide(near).check()
            j_fault = next((f for f in guide_faults if "the program has no `J`" in f), "")
            self.assertTrue(j_fault.startswith("docs/guide/keys.md"), guide_faults)
            issues = []

            def gh_guide(command, **more):
                if command[2] == "create":
                    issues.append({"number": 1, "title": self.program_repair.TITLE, "body": more["input"], "author": BOT_AUTHOR})
                return mock.Mock(stdout=json.dumps(issues))

            self.program_repair.tell("rizonesoft/Minesweeper", [j_fault], run=gh_guide, has_readme_kit=True)
            self.assertIn("Source: https://github.com/rizonesoft/Minesweeper/blob/main/docs/guide/keys.md", issues[0]["body"])
            keys_path.write_text(keys_orig, encoding="utf-8")
            # Broken guide link.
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

    def test_online_check_about_outward_404_live_404_and_unreachable_retention(self):
        with tempfile.TemporaryDirectory(prefix="ms-drift-online-") as tmp:
            _, near = _seed_program_repo(Path(tmp))
            fact = self.program_pages.facts(near)
            built = self.program_pages.site(near, members=self.members)
            about_ok = {"description": fact["line"], "homepage": fact["address"] or "", "topics": fact["topics"]}
            raw_map = {k: (v if isinstance(v, bytes) else v.encode("utf-8")) for k, v in built.items()}
            site_base = fact["address"].rstrip("/")

            def make_get(about_payload=None, about_status=200, live_404=None, outward_status=200, outward_url=None):
                def get(url, **kw):
                    if "api.github.com/repos/" in url:
                        return about_status, json.dumps(about_ok if about_payload is None else about_payload).encode("utf-8")
                    if url.startswith(site_base):
                        rel = url[len(site_base):].lstrip("/").partition("?")[0]
                        if rel.startswith("nothing-is-here-"):
                            return 404, (raw_map["404.html"] if live_404 is None else live_404)
                        key = rel or "index.html"
                        return (200, raw_map[key]) if key in raw_map else (404, b"")
                    if outward_url and outward_url in url:
                        return outward_status, b""
                    return 200, b""
                return get

            # 1. GitHub About drift detected.
            old, unknown = self.program_pages.check(
                near, pictures=False, online=True, members=self.members,
                get=make_get(about_payload={**about_ok, "description": "Wrong description"}),
            )
            self.assertTrue(any("description" in f for f in old), old)
            self.assertEqual(unknown, [])
            # 2. Outward link 404 detected.
            old, unknown = self.program_pages.check(
                near, pictures=False, online=True, members=self.members,
                get=make_get(outward_status=404, outward_url="https://impossibleos.co/"),
            )
            self.assertTrue(any("https://impossibleos.co/" in f for f in old), old)
            # 3. Live 404 response body change detected.
            old, unknown = self.program_pages.check(
                near, pictures=False, online=True, members=self.members,
                get=make_get(live_404=b"<html>tampered 404</html>"),
            )
            self.assertTrue(any("404.html" in f or "nothing-is-here" in f for f in old), old)
            # 4. Unreachable external service sets unknown, exits 1 from program_repair.main(), and retains bot issue.
            bot_issues = [{"number": 12, "title": self.program_repair.TITLE, "body": "A machine cannot put this right:\n\n    old\n", "author": BOT_AUTHOR}]
            calls = []

            def gh_keep(command, **more):
                calls.append(command[2])
                if command[2] == "close":
                    bot_issues.clear()
                return mock.Mock(stdout=json.dumps(bot_issues))

            real_check = self.program_pages.check
            real_tell = self.program_repair.tell
            with mock.patch.object(self.program_pages, "family", return_value=self.members), \
                    mock.patch.object(self.program_pages, "check", lambda *a, **kw: real_check(*a, **{**kw, "members": self.members, "get": make_get(about_status=503)})), \
                    mock.patch.object(self.program_repair, "tell", lambda repo, faults, **kw: real_tell(repo, faults, run=gh_keep, **kw)):
                rc = self.program_repair.main([str(near), "--repository", "rizonesoft/Minesweeper", "--expected-sdk", self.sdk_commit])
            self.assertEqual(rc, 1)
            self.assertEqual(len(bot_issues), 1)
            self.assertNotIn("close", calls)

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
            # Damaged .git metadata refuses site build explicitly without calling rmtree on read-only .git objects.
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
            # End-to-end program_repair.main() repairs, defers issue closure (sure=False) until publish, and leaves caller untouched.
            bot_issues = [{"number": 4, "title": self.program_repair.TITLE, "body": "A machine cannot put this right:\n\n    old\n", "author": BOT_AUTHOR}]
            calls = []

            def gh_mock(command, **more):
                calls.append(command[2])
                if command[2] == "close":
                    bot_issues.clear()
                elif command[2] == "edit":
                    bot_issues[0]["body"] = more["input"]
                return mock.Mock(stdout=json.dumps(bot_issues))

            fact = self.program_pages.facts(near)
            about_ok = {"description": fact["line"], "homepage": fact["address"] or "", "topics": fact["topics"]}
            real_check = self.program_pages.check
            real_tell = self.program_repair.tell
            with mock.patch.object(self.program_pages, "family", return_value=self.members), \
                    mock.patch.object(self.program_pages, "check", lambda *a, **kw: real_check(*a, **{**kw, "members": self.members, "get": lambda u, **g: (200, json.dumps(about_ok).encode())})), \
                    mock.patch.object(self.program_repair, "tell", lambda repo, faults, **kw: real_tell(repo, faults, run=gh_mock, **kw)):
                rc = self.program_repair.main([str(near), "--repository", "rizonesoft/Minesweeper", "--expected-sdk", self.sdk_commit, "--proof", *YES])
            self.assertEqual(rc, 0)
            self.assertEqual(int(_git(far, "rev-list", "--count", "main").stdout.strip()), before_count + 1)
            # Deferred closure keeps bot issue open immediately after repair.
            self.assertEqual(len(bot_issues), 1)
            self.assertNotIn("close", calls)
            # Caller working tree stays untouched by isolated sibling repair.
            self.assertEqual((near / "README.md").read_bytes(), drifted)
            # Raw-byte comparison on origin.git confirms zero alteration outside page marks.
            repaired_raw = _git_bytes(far, "show", "main:README.md")
            self.assertEqual(
                self.program_repair._outside_page_marks(repaired_raw),
                self.program_repair._outside_page_marks(readme_orig),
            )
            # Second run (clean repo, live matches) is a no-op with 0 new commits on bare origin.git and closes the bot issue.
            calls.clear()
            _git(near, "pull", "-q", "origin", "main")
            out = tmp / "site"
            built = self.program_pages.site(near, members=self.members)
            self.program_site.write(built, out)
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
                raw_map = {k: (v if isinstance(v, bytes) else v.encode("utf-8")) for k, v in built.items()}
                site_base = fact["address"].rstrip("/")

                def clean_get(url, **kw):
                    if "api.github.com/repos/" in url:
                        return 200, json.dumps(about_ok).encode("utf-8")
                    if url.startswith(site_base):
                        rel = url[len(site_base):].lstrip("/").partition("?")[0]
                        if rel.startswith("nothing-is-here-"):
                            return 404, raw_map["404.html"]
                        target = rel + "index.html" if (not rel or rel.endswith("/")) else rel
                        return 200, raw_map[target]
                    return 200, b""

                with mock.patch.object(self.program_pages, "family", return_value=self.members), \
                        mock.patch.object(self.program_pages, "check", lambda *a, **kw: real_check(*a, **{**kw, "members": self.members, "get": clean_get})), \
                        mock.patch.object(self.program_repair, "tell", lambda repo, faults, **kw: real_tell(repo, faults, run=gh_mock, **kw)):
                    rc2 = self.program_repair.main([str(near), "--repository", "rizonesoft/Minesweeper", "--expected-sdk", self.sdk_commit, "--proof", *YES])
                self.assertEqual(rc2, 0)
                self.assertEqual(int(_git(far, "rev-list", "--count", "main").stdout.strip()), before_count + 1)
                self.assertIn("close", calls)
                self.assertEqual(bot_issues, [])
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

    def test_outside_page_crlf_and_identity_copy_preservation_and_proof_guard(self):
        with tempfile.TemporaryDirectory(prefix="ms-drift-prose-") as tmp:
            tmp = Path(tmp)
            far, near = _seed_program_repo(tmp)
            # 1. Raw CRLF README repaired through bare origin preserves every CRLF byte outside generated page marks.
            crlf_orig = (near / "README.md").read_bytes().replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
            crlf_drifted = crlf_orig.replace(b"<!-- page:status -->\r\n", b"<!-- page:status -->\r\nOld ", 1)
            (near / "README.md").write_bytes(crlf_drifted)
            _git(near, "add", "README.md")
            _git(near, "commit", "-qm", "crlf drift")
            _git(near, "push", "-q", "origin", "main")
            with mock.patch.object(self.program_pages, "family", return_value=self.members):
                parts = self.program_repair.repair(near, proof=YES, expected_sdk=self.sdk_commit)
            self.assertIn("status", parts)
            repaired_crlf = _git_bytes(far, "show", "main:README.md")
            self.assertIn(b"\r\n", repaired_crlf)
            self.assertEqual(
                self.program_repair._outside_page_marks(repaired_crlf),
                self.program_repair._outside_page_marks(crlf_orig),
            )
            # 2. Proof modifying human prose outside page marks is rejected after prove().
            _git(near, "pull", "-q", "origin", "main")
            (near / "README.md").write_bytes(crlf_drifted)
            _git(near, "add", "README.md")
            _git(near, "commit", "-qm", "prose tamper setup")
            _git(near, "push", "-q", "origin", "main")
            tamper = [sys.executable, "-c", "from pathlib import Path; p=Path('README.md'); p.write_bytes(p.read_bytes()+b'\\nhuman tamper\\n')"]
            with mock.patch.object(self.program_pages, "family", return_value=self.members):
                with self.assertRaisesRegex(self.program_repair.OperationalError, "outside its generated page marks"):
                    self.program_repair.repair(near, proof=tamper, expected_sdk=self.sdk_commit)
            # 3. Real identity/README.md + identity/icon-64.png repair preserves all prose outside <!-- family ... --> fields.
            owner_far = tmp / "Icons.git"
            owner_work = tmp / "icons"
            subprocess.run(["git", "init", "-q", "--bare", "-b", "main", str(owner_far)], check=True)
            subprocess.run(["git", "init", "-q", "-b", "main", str(owner_work)], check=True)
            _git(owner_work, "config", "core.autocrlf", "false")
            (owner_work / "icons/color/64").mkdir(parents=True)
            (owner_work / "icons/color/64/minesweeper.png").write_bytes(b"icon-v1")
            _git(owner_work, "add", "-A")
            _git(owner_work, "commit", "-qm", "v1")
            _git(owner_work, "remote", "add", "origin", str(owner_far))
            _git(owner_work, "push", "-q", "-u", "origin", "main")
            c1 = _git(owner_work, "rev-parse", "HEAD").stdout.strip()
            (owner_work / "icons/color/64/minesweeper.png").write_bytes(b"icon-v2")
            _git(owner_work, "add", "-A")
            _git(owner_work, "commit", "-qm", "v2")
            _git(owner_work, "push", "-q", "origin", "main")
            c2 = _git(owner_work, "rev-parse", "HEAD").stdout.strip()
            id_far = tmp / "App.git"
            id_near = tmp / "app"
            subprocess.run(["git", "init", "-q", "--bare", "-b", "main", str(id_far)], check=True)
            subprocess.run(["git", "init", "-q", "-b", "main", str(id_near)], check=True)
            _git(id_near, "config", "core.autocrlf", "false")
            (id_near / "identity").mkdir()
            (id_near / "identity/icon-64.png").write_bytes(b"icon-v1")
            s1 = hashlib.sha256(b"icon-v1").hexdigest()
            s2 = hashlib.sha256(b"icon-v2").hexdigest()
            prose_top = "Handwritten heading.\r\n\r\n"
            prose_bot = "\r\n\r\nHandwritten history note kept verbatim.\r\n"
            field_tpl = "At <!-- family commit icon-64.png -->{c}<!-- /family --> sum <!-- family sum icon-64.png -->`{s}`<!-- /family -->."
            (id_near / "identity/README.md").write_bytes((prose_top + field_tpl.format(c=c1, s=s1) + prose_bot).encode("utf-8"))
            _git(id_near, "add", "-A")
            _git(id_near, "commit", "-qm", "seed identity")
            _git(id_near, "remote", "add", "origin", str(id_far))
            _git(id_near, "push", "-q", "-u", "origin", "main")
            fam_data = {
                "members": [
                    {"name": "ImpossibleIcons", "short": "IC", "header": False, "kind": "family", "line": "Icons", "site": None, "repository": "https://github.com/rizonesoft/ImpossibleIcons"},
                    {"name": "App", "short": "AP", "header": False, "kind": "app", "line": "App", "site": None, "repository": "https://github.com/rizonesoft/App"},
                ],
                "owned": [],
                "rows": [{"kind": "copy", "owner": "ImpossibleIcons", "from": "icons/color/64/minesweeper.png", "consumer": "App", "to": "identity/icon-64.png"}],
            }
            fam = self.family_sync.Family(fam_data, beside=None, cache=tmp / "id-cache", addresses={"ImpossibleIcons": str(owner_far), "App": str(id_far)})
            done, left, unknown = self.family_sync.repair(fam, "App", id_near, proof=YES)
            self.assertEqual((len(done), left, unknown), (1, [], []))
            expected_id = (prose_top + field_tpl.format(c=c2, s=s2) + prose_bot).encode("utf-8")
            self.assertEqual(_git_bytes(id_far, "show", "main:identity/README.md"), expected_id)
            self.assertEqual(_git_bytes(id_far, "show", "main:identity/icon-64.png"), b"icon-v2")

    def test_competing_push_expected_sdk_race_and_atomic_tiers_rollback(self):
        with tempfile.TemporaryDirectory(prefix="ms-drift-pin-") as tmp:
            tmp = Path(tmp)
            far, near = _seed_program_repo(tmp)
            # 1. Real competing push during publish() retries cleanly and preserves the competing commit.
            other = tmp / "other"
            _git(tmp, "clone", "-q", str(far), str(other))
            _git(other, "config", "core.autocrlf", "false")
            attempt = {"n": 0}

            def racing_change(work):
                attempt["n"] += 1
                if attempt["n"] == 1:
                    (other / "concurrent.txt").write_bytes(b"from other writer\n")
                    _git(other, "add", "concurrent.txt")
                    _git(other, "commit", "-qm", "competing push")
                    _git(other, "push", "-q", "origin", "main")
                (Path(work) / "repair.txt").write_bytes(b"from repair\n")
                return ["repair.txt"], "repair commit", True

            res = self.program_repair.publish(near, racing_change, expected_sdk=self.sdk_commit)
            self.assertTrue(res)
            self.assertEqual(attempt["n"], 2)
            self.assertEqual(_git_bytes(far, "show", "main:concurrent.txt"), b"from other writer\n")
            self.assertEqual(_git_bytes(far, "show", "main:repair.txt"), b"from repair\n")
            # 2. Pin moved between attempts fails operationally without overwriting origin.
            other_sdk = "b" * 40

            def pin_race_change(work):
                _git(other, "pull", "-q", "origin", "main")
                (other / "sdk.json").write_bytes((json.dumps({"sdk": "ImpossibleSDK", "commit": other_sdk}) + "\n").encode("utf-8"))
                _git(other, "add", "sdk.json")
                _git(other, "commit", "-qm", "move pin")
                _git(other, "push", "-q", "origin", "main")
                (Path(work) / "pin-race.txt").write_bytes(b"should never land\n")
                return ["pin-race.txt"], "should fail", True

            with self.assertRaisesRegex(self.program_repair.OperationalError, "sdk.json moved in between"):
                self.program_repair.publish(near, pin_race_change, expected_sdk=self.sdk_commit)
            self.assertEqual(json.loads(_git_bytes(far, "show", "main:sdk.json"))["commit"], other_sdk)
            # 3. Atomic sdk.json + tests/sdk_tiers.json upgrade and rollback on failed proof.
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
            fam.open(["ImpossibleSDK", "Taker"])
            with mock.patch.object(fam, "judge", return_value=("behind", "8 days ago")):
                done, left, _ = self.family_sync.repair(fam, "Taker", t_near, pins=True, proof=[sys.executable, "-c", "raise SystemExit(1)"], expected_sdk=sdk1)
            self.assertEqual(done, [])
            self.assertEqual(len(left), 1)
            self.assertEqual(len(fam.operational), 1)
            self.assertEqual(json.loads(_git_bytes(t_far, "show", "main:sdk.json"))["commit"], sdk1)
            self.assertEqual(json.loads(_git_bytes(t_far, "show", "main:tests/sdk_tiers.json"))["commit"], sdk1)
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
            self.assertEqual(json.loads(_git_bytes(t_far, "show", "main:sdk.json"))["commit"], sdk2)
            self.assertEqual(json.loads(_git_bytes(t_far, "show", "main:tests/sdk_tiers.json"))["libraries"], [["alpha", "beta"]])

    def test_issue_authorship_remediation_run_url_dedupe_and_operational_main_exit(self):
        with tempfile.TemporaryDirectory(prefix="ms-drift-issue-") as tmp:
            _, near = _seed_program_repo(Path(tmp))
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
            # Real program_repair.main() operational failure exits 1 and leaves the open bot issue unclosed.
            calls.clear()
            real_tell = self.program_repair.tell
            with mock.patch.object(self.program_repair, "tell", lambda repo, faults, **kw: real_tell(repo, faults, run=gh, **kw)):
                rc_op = self.program_repair.main([str(near), "--repository", "rizonesoft/Minesweeper", "--expected-sdk", "0" * 40])
            self.assertEqual(rc_op, 1)
            self.assertNotIn("close", calls)
            self.assertEqual([i["number"] for i in issues], [7, 8])
            # Clean issue close leaves human copycat untouched.
            calls.clear()
            self.program_repair.tell("rizonesoft/Minesweeper", [], run=gh, sure=True, has_readme_kit=True)
            self.assertEqual(calls, ["list", "close"])
            self.assertEqual([i["number"] for i in issues], [7])

    def test_guide_fault_issue_lifecycle_and_partial_operational_preservation(self):
        with tempfile.TemporaryDirectory(prefix="ms-drift-guide-life-") as tmp:
            far, near = _seed_program_repo(Path(tmp))
            keys_path = near / "docs/guide/keys.md"
            keys_orig = keys_path.read_text(encoding="utf-8")
            keys_bad = keys_orig.replace("| `H` |", "| `J` | | Jumps. |\n| `H` |", 1)
            self.assertNotEqual(keys_bad, keys_orig)
            keys_path.write_text(keys_bad, encoding="utf-8")
            _git(near, "add", "docs/guide/keys.md")
            _git(near, "commit", "-qm", "plant nonexistent key J")
            _git(near, "push", "-q", "origin", "main")

            calls, commands, issues = [], [], [
                {"number": 7, "title": self.program_repair.TITLE, "body": "A machine cannot put this right:\n\n    human\n", "author": {"login": "some-person"}},
            ]

            def gh(command, **more):
                calls.append(command[2])
                commands.append((list(command), more.get("input")))
                if command[2] == "create":
                    issues.append({"number": 8, "title": self.program_repair.TITLE, "body": more["input"], "author": BOT_AUTHOR})
                elif command[2] == "edit":
                    issues[-1]["body"] = more["input"]
                elif command[2] == "close":
                    issues[:] = [i for i in issues if str(i["number"]) != command[3]]
                return mock.Mock(stdout=json.dumps(issues))

            real_check = self.program_pages.check
            real_tell = self.program_repair.tell

            def live_check_for(repo, *a, **kw):
                fact = self.program_pages.facts(repo)
                built = self.program_pages.site(repo, members=self.members)
                about_ok = {"description": fact["line"], "homepage": fact["address"] or "", "topics": fact["topics"]}
                raw_map = {k: (v if isinstance(v, bytes) else v.encode("utf-8")) for k, v in built.items()}
                site_base = fact["address"].rstrip("/")

                def clean_get(url, **gkw):
                    if "api.github.com/repos/" in url:
                        return 200, json.dumps(about_ok).encode("utf-8")
                    if url.startswith(site_base):
                        rel = url[len(site_base):].lstrip("/").partition("?")[0]
                        if rel.startswith("nothing-is-here-"):
                            return 404, raw_map["404.html"]
                        target = rel + "index.html" if (not rel or rel.endswith("/")) else rel
                        return 200, raw_map[target]
                    return 200, b""

                return real_check(repo, *a, **{**kw, "members": self.members, "get": clean_get})

            argv = [
                str(near), "--repository", "rizonesoft/Minesweeper",
                "--expected-sdk", self.sdk_commit,
                "--check", sys.executable, "tools/readme_kit.py", "guide",
                "--proof", *YES,
            ]
            # Run 1: planted J creates bot issue #8, leaving human copycat #7 untouched.
            calls.clear()
            commands.clear()
            env1 = {"GITHUB_SERVER_URL": "https://github.com", "GITHUB_REPOSITORY": "rizonesoft/Minesweeper", "GITHUB_RUN_ID": "101"}
            with mock.patch.dict(os.environ, env1), \
                    mock.patch.object(self.program_pages, "family", return_value=self.members), \
                    mock.patch.object(self.program_pages, "check", live_check_for), \
                    mock.patch.object(self.program_repair, "tell", lambda repo, faults, **kw: real_tell(repo, faults, run=gh, **kw)):
                rc1 = self.program_repair.main(argv)
            self.assertEqual(rc1, 0)
            self.assertEqual(calls, ["list", "create"])
            self.assertEqual([i["number"] for i in issues], [7, 8])
            self.assertEqual(issues[0]["body"], "A machine cannot put this right:\n\n    human\n")
            body_run1 = issues[-1]["body"]
            self.assertTrue(any(ln.startswith("    ") and "docs/guide/keys.md" in ln and "`J`" in ln for ln in body_run1.splitlines()), body_run1)
            self.assertIn("Source: https://github.com/rizonesoft/Minesweeper/blob/main/docs/guide/keys.md", body_run1)
            self.assertIn("Fix: python3 tools/readme_kit.py guide", body_run1)
            self.assertIn("Verify: python3 tools/readme_kit.py check --live", body_run1)
            self.assertIn("First seen in run: https://github.com/rizonesoft/Minesweeper/actions/runs/101", body_run1)

            # Run 2: same fault under a new GITHUB_RUN_ID creates no second issue and makes zero edit calls.
            calls.clear()
            env2 = {"GITHUB_SERVER_URL": "https://github.com", "GITHUB_REPOSITORY": "rizonesoft/Minesweeper", "GITHUB_RUN_ID": "202"}
            with mock.patch.dict(os.environ, env2), \
                    mock.patch.object(self.program_pages, "family", return_value=self.members), \
                    mock.patch.object(self.program_pages, "check", live_check_for), \
                    mock.patch.object(self.program_repair, "tell", lambda repo, faults, **kw: real_tell(repo, faults, run=gh, **kw)):
                rc2 = self.program_repair.main(argv)
            self.assertEqual(rc2, 0)
            self.assertEqual(calls, ["list"])
            self.assertEqual(issues[-1]["body"], body_run1)

            # Run 3: combined partial drift + operational failure makes zero gh calls; tell(..., sure=False) makes zero edits.
            calls.clear()
            with mock.patch.object(self.program_pages, "family", return_value=self.members), \
                    mock.patch.object(self.program_pages, "check", return_value=(["README.md: stale status"], [])) as check_mock, \
                    mock.patch.object(self.program_repair, "extra_check", side_effect=self.program_repair.OperationalError("guide check timed out")) as extra_mock, \
                    mock.patch.object(self.program_repair, "tell", lambda repo, faults, **kw: real_tell(repo, faults, run=gh, **kw)):
                rc3 = self.program_repair.main(argv)
            self.assertEqual(rc3, 1)
            check_mock.assert_called_once()
            extra_mock.assert_called_once()
            self.assertEqual(calls, [])
            self.assertEqual(issues[-1]["body"], body_run1)
            self.assertEqual([i["number"] for i in issues], [7, 8])
            self.program_repair.tell("rizonesoft/Minesweeper", ["partial only"], run=gh, sure=False, has_readme_kit=True)
            self.assertEqual(calls, ["list"])
            self.assertEqual(issues[-1]["body"], body_run1)

            # Run 4: fixing J alongside README status drift commits a repair (repaired=True, sure=False), keeping bot issue #8 open.
            keys_path.write_text(keys_orig, encoding="utf-8")
            readme_orig = (near / "README.md").read_bytes()
            readme_drifted = readme_orig.replace(b"<!-- page:status -->\n", b"<!-- page:status -->\nDrifted ", 1)
            self.assertNotEqual(readme_drifted, readme_orig)
            (near / "README.md").write_bytes(readme_drifted)
            _git(near, "add", "docs/guide/keys.md", "README.md")
            _git(near, "commit", "-qm", "fix J and plant README drift")
            _git(near, "push", "-q", "origin", "main")
            before_count = int(_git(far, "rev-list", "--count", "main").stdout.strip())
            calls.clear()
            with mock.patch.object(self.program_pages, "family", return_value=self.members), \
                    mock.patch.object(self.program_pages, "check", live_check_for), \
                    mock.patch.object(self.program_repair, "tell", lambda repo, faults, **kw: real_tell(repo, faults, run=gh, **kw)):
                rc4 = self.program_repair.main(argv)
            self.assertEqual(rc4, 0)
            self.assertEqual(int(_git(far, "rev-list", "--count", "main").stdout.strip()), before_count + 1)
            self.assertNotIn("close", calls)
            self.assertEqual([i["number"] for i in issues], [7, 8])

            # Run 5: clean deployed state makes 0 new commits and closes bot issue #8 with "Nothing is left.", leaving human #7.
            _git(near, "pull", "-q", "origin", "main")
            calls.clear()
            commands.clear()
            with mock.patch.object(self.program_pages, "family", return_value=self.members), \
                    mock.patch.object(self.program_pages, "check", live_check_for), \
                    mock.patch.object(self.program_repair, "tell", lambda repo, faults, **kw: real_tell(repo, faults, run=gh, **kw)):
                rc5 = self.program_repair.main(argv)
            self.assertEqual(rc5, 0)
            self.assertEqual(int(_git(far, "rev-list", "--count", "main").stdout.strip()), before_count + 1)
            self.assertEqual(calls, ["list", "close"])
            close_cmd = next(cmd for cmd, _ in commands if cmd[2] == "close")
            self.assertIn("Nothing is left.", close_cmd)
            self.assertEqual([i["number"] for i in issues], [7])

    def test_extra_check_isolation_real_timeout_tree_kill_and_partial_write_recovery(self):
        with tempfile.TemporaryDirectory(prefix="ms-drift-iso-") as tmp:
            tmp = Path(tmp)
            far, near = _seed_program_repo(tmp)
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
            guide_out = self.program_repair.extra_check([sys.executable, "tools/readme_kit.py", "guide"], near)
            self.assertEqual(guide_out, [])
            # Mutation inside extra_check raises OperationalError without touching caller checkout.
            with self.assertRaisesRegex(self.program_repair.OperationalError, "modified its checkout"):
                self.program_repair.extra_check([sys.executable, "-c", "open('evil.txt','w').write('x')"], near)
            self.assertFalse((near / "evil.txt").exists())
            # Real process-tree timeout teardown kills grandchild so delayed marker is never written.
            grandchild_ready = tmp / "grandchild-ready.txt"
            grandchild_marker = tmp / "grandchild-ran.txt"
            grandchild_script = tmp / "grandchild.py"
            parent_script = tmp / "parent.py"
            grandchild_script.write_text(
                "import pathlib, sys, time\n"
                "pathlib.Path(sys.argv[1]).write_text('started', encoding='utf-8')\n"
                "time.sleep(3.0)\n"
                "pathlib.Path(sys.argv[2]).write_text('alive', encoding='utf-8')\n",
                encoding="utf-8",
            )
            parent_script.write_text(
                "import subprocess, sys, time\n"
                "subprocess.Popen([sys.executable, sys.argv[1], sys.argv[2], sys.argv[3]])\n"
                "time.sleep(10)\n",
                encoding="utf-8",
            )
            with self.assertRaises(subprocess.TimeoutExpired):
                self.program_repair._run_tree(
                    [sys.executable, str(parent_script), str(grandchild_script), str(grandchild_ready), str(grandchild_marker)],
                    tmp, self.program_repair._safe_env(), timeout=1.5,
                )
            self.assertTrue(grandchild_ready.exists(), "grandchild did not start before _run_tree timeout")
            time.sleep(3.5)
            self.assertFalse(grandchild_marker.exists(), "grandchild survived _run_tree timeout teardown")
            # Real mid-staging partial write / ENOSPC leaves previous site byte-for-byte intact.
            out_dir = tmp / "site-keep"
            good_files = self.program_pages.site(near, members=self.members)
            self.program_site.write(good_files, out_dir)
            snap_before = {p.relative_to(out_dir).as_posix(): p.read_bytes() for p in sorted(out_dir.rglob("*")) if p.is_file()}
            real_write_bytes = Path.write_bytes
            writes = {"n": 0}

            def fail_after_partial(self_path, data):
                writes["n"] += 1
                if writes["n"] >= 3:
                    raise OSError(28, "No space left on device")
                return real_write_bytes(self_path, data)

            with mock.patch.object(Path, "write_bytes", fail_after_partial), self.assertRaises(OSError):
                readme_kit.build_and_audit(near, self.sdk_dir, self.sdk_commit, out_dir, boundary=tmp)
            self.assertGreaterEqual(writes["n"], 3)
            snap_after = {p.relative_to(out_dir).as_posix(): p.read_bytes() for p in sorted(out_dir.rglob("*")) if p.is_file()}
            self.assertEqual(snap_after, snap_before)
            # Real promote() sharing violation leaves backup intact and recover() restores prior site byte-for-byte.
            backup = self.program_site._backup_of(out_dir)
            real_rename = Path.rename

            def fail_promote(src, dst):
                if Path(src) == backup or (Path(dst) == out_dir and Path(src) != backup):
                    raise PermissionError(13, "sharing violation")
                return real_rename(src, dst)

            with mock.patch.object(readme_kit, "run_audit", return_value=0), \
                    mock.patch.object(Path, "rename", fail_promote), \
                    self.assertRaises(PermissionError):
                readme_kit.build_and_audit(near, self.sdk_dir, self.sdk_commit, out_dir, boundary=tmp)
            self.assertTrue(backup.exists())
            self.assertTrue(self.program_site.recover(out_dir, expected_origin="<loc>https://minesweeper.impossibleos.co/"))
            snap_recovered = {p.relative_to(out_dir).as_posix(): p.read_bytes() for p in sorted(out_dir.rglob("*")) if p.is_file()}
            self.assertEqual(snap_recovered, snap_before)
            # Clean no-op publish leaves bare origin.git commit count unchanged.
            marker.unlink()
            before_count = int(_git(far, "rev-list", "--count", "main").stdout.strip())
            self.assertIsNone(self.program_repair.publish(near, lambda work: (["README.md"], "noop", True)))
            self.assertEqual(int(_git(far, "rev-list", "--count", "main").stdout.strip()), before_count)

    def test_site_and_pinned_program_repair_workflow_guards(self):
        site_wf = yaml.safe_load((ROOT / ".github/workflows/site.yml").read_text(encoding="utf-8"))
        self.assertEqual(site_wf["jobs"]["repair"]["with"]["check"], "python tools/readme_kit.py guide")
        self.assertEqual(site_wf["jobs"]["look"]["needs"], "repair")
        self.assertEqual(site_wf["jobs"]["look"]["permissions"], {"contents": "read", "actions": "read"})
        for step in site_wf["jobs"]["look"]["steps"]:
            if "uses" in step:
                self.assertRegex(step["uses"], r"^[\w.-]+/[\w.-]+@[0-9a-f]{40}$")
        self.assertEqual(site_wf["jobs"]["site"]["needs"], "look")
        self.assertEqual(site_wf["jobs"]["site"]["if"], "${{ !cancelled() && needs.look.result == 'success' }}")
        self.assertEqual(site_wf["jobs"]["site"]["with"]["commit"], "${{ needs.look.outputs.commit }}")
        repair_wf = (self.sdk_dir / ".github/workflows/program-repair.yml").read_text(encoding="utf-8")
        self.assertIn("EXTRA_CHECK: ${{ inputs.check }}", repair_wf)
        self.assertIn("steps.pages.outcome == 'success'", repair_wf)
        # Note: legacy_pin and missing_check in the SDK workflow only permit upgrading pre-feature SDK pins;
        # every runtime failure on the pinned SDK blocks steps.copies and steps.pins.
        self.assertIn("steps.pages.outputs.legacy_pin == 'true'", repair_wf)
        self.assertIn("steps.pages.outputs.missing_check == 'true'", repair_wf)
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
