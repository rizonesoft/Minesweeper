#!/usr/bin/env python3
"""Whether Impossible SDK has what a Need of the plan waits for: exit 0 when it has.

    python3 tools/sdk_ready.py caption    the probe of that Need in todo/plan.json
    python3 tools/sdk_ready.py --pinned caption    whether the SDK this program is built with has it

tools/sdk_needs.json lists what is needed. Section probes use SDK main and event fields use its latest successful main build, never its
working files, where a run may be in the middle of something, or with --pinned in the commit of sdk.json. Main is fetched when the last look is ten minutes old;
without a network the last one fetched is used. What is missing is printed.
"""
import json
import os
import re
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SDK = Path(os.environ.get("IMPOSSIBLE_SDK_REPO", ROOT.parent / "SDK"))


MARK = ROOT / "build/sdk-fetched"


def git(*arguments, seconds=3):
    clean = {k: v for k, v in os.environ.items() if not k.startswith("GIT_")}
    try:
        done = subprocess.run(["git", "-C", str(SDK), *arguments], capture_output=True, text=True, encoding="utf-8",
                              timeout=seconds, stdin=subprocess.DEVNULL, env={**clean, "GIT_TERMINAL_PROMPT": "0"})
    except (OSError, subprocess.TimeoutExpired):
        return None
    return done.stdout if done.returncode == 0 else None


def newest():
    """A reader of files in the commit that is the SDK's main now. The probe has ten seconds in all."""
    if not MARK.is_file() or time.time() - MARK.stat().st_mtime > 600:
        if git("fetch", "--porcelain", "origin", "main", seconds=5) is not None:
            MARK.parent.mkdir(exist_ok=True)
            MARK.touch()
    return at((git("rev-parse", "origin/main") or "").strip())


def at(commit):
    return lambda path: (git("show", f"{commit}:{path}") if commit else None) or ""


def green_build():
    """Some SDK changes ship directly without a roadmap section."""
    try:
        result = subprocess.run(["gh", "run", "list", "--workflow", "build.yml", "--branch", "main",
                                 "--status", "success", "--limit", "1", "--json", "headSha",
                                 "--jq", ".[0].headSha"], cwd=SDK, text=True, capture_output=True, timeout=4)
    except (OSError, subprocess.TimeoutExpired):
        return ""
    sha = result.stdout.strip()
    if result.returncode or not re.fullmatch(r"[0-9a-f]{40}", sha):
        return ""
    if git("cat-file", "-e", sha) is None:
        git("fetch", "-q", "origin", "main")
    return sha


def missing(need, read):
    """The sections of the SDK's plan that `need` waits for and that are not stamped."""
    if "event_field" in need:
        field = need["event_field"]
        return [] if field in read("include/impossible/window.h") else [field]
    plan = read("todo/implementation-plan.md")
    if not plan:
        return [f"no Impossible SDK to ask in {SDK}"]
    return [section for section in need["sections"] if not re.search(rf"^\| \[x\] +\| {section} +\|", plan, re.M)]


def landed(request):
    """A planned or acknowledged job alone does not deliver the API."""
    try:
        result = subprocess.run(["helio", "show", request, "--json"], cwd=ROOT, capture_output=True,
                                text=True, check=True, timeout=3)
        job = json.loads(result.stdout)
    except (OSError, subprocess.SubprocessError, ValueError):
        return []
    return job.get("landed", []) if job.get("to") == "impossible/apps" else []


def request_missing(request, commit):
    changes = landed(request)
    if changes and all(re.fullmatch(r"[0-9a-f]{7,40}", sha) and
                       git("merge-base", "--is-ancestor", sha, commit) is not None for sha in changes):
        return []
    return [request]


def main(arguments):
    needs = json.loads((ROOT / "tools/sdk_needs.json").read_text(encoding="utf-8"))
    pinned = arguments[:1] == ["--pinned"]
    arguments = arguments[pinned:]
    if len(arguments) != 1 or arguments[0] not in needs:
        raise SystemExit(f"usage: sdk_ready.py [--pinned] {'|'.join(needs)}")
    need = needs[arguments[0]]
    if pinned or "event_field" in need or "request" in need:
        sha = json.loads((ROOT / "sdk.json").read_text(encoding="utf-8"))["commit"] if pinned else green_build()
        lacks = request_missing(need["request"], sha) if "request" in need else missing(need, at(sha))
    else:
        lacks = missing(need, newest())
    print("\n".join(f"missing: {what}" for what in lacks) or "ready")
    return bool(lacks)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
