"""The pages of this program, made and checked by the SDK of the very commit in sdk.json.

    python3 tools/readme_kit.py screenshots      the pictures of docs/screenshots, from the capture build
    python3 tools/readme_kit.py readme           the parts of README.md that app.json says
    python3 tools/readme_kit.py guide            checks docs/guide and docs/building.md against the program
    python3 tools/readme_kit.py site --out DIR   the website inside the repo; add --audit and --links as needed
    python3 tools/readme_kit.py audit DIR        runs the pinned SDK's audit.mjs against DIR
    python3 tools/readme_kit.py live ...         runs the pinned SDK's live.py
    python3 tools/readme_kit.py check [--live]   everything (pages and guide), with --live what GitHub says too

The SDK beside this repository can be a newer one, whose pages look different. Every option of its tools/program_pages.py
works here as well.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SDK = ROOT.parent / "SDK"


def pinned_sdk(root=ROOT, sdk=None):
    """(commit, folder) for the pinned SDK commit copied out of the history of sdk without modifying sdk."""
    explicit = sdk is not None
    if not explicit:
        sdk = SDK
    env_sdk = None if explicit else os.environ.get("IMPOSSIBLE_SDK_DIR")
    use_staged = (
        not explicit
        and bool(env_sdk)
        and not (sdk / ".git").exists()
        and (Path(env_sdk) / "tools/app_build.py").is_file()
    )
    source = Path(env_sdk) if use_staged else sdk
    if not (source / "tools/app_build.py").is_file():
        raise SystemExit(f"readme_kit: Impossible SDK is not in {source}: docs/building.md says how to get it")
    tools = str(source / "tools")
    inserted = False
    if tools not in sys.path:
        sys.path.insert(0, tools)
        inserted = True
    try:
        import app_build
    finally:
        if inserted:
            sys.path.remove(tools)
    commit = app_build.pinned(root)
    if use_staged:
        return commit, source
    return commit, app_build.sdk_at(commit, sdk)


def kit(root=ROOT, sdk=None):
    """tools/program_pages.py of the pinned commit, copied out of the history of the SDK as the build does it."""
    return pinned_sdk(root, sdk)[1] / "tools/program_pages.py"


def _load_sdk_modules(sdk_dir):
    sys.dont_write_bytecode = True
    tools_dir = str(sdk_dir / "tools")
    inserted = False
    if tools_dir not in sys.path:
        sys.path.insert(0, tools_dir)
        inserted = True
    try:
        import program_pages
        import program_site
        return program_pages, program_site
    finally:
        if inserted and tools_dir in sys.path:
            sys.path.remove(tools_dir)


def _link_dir(target, link_path):
    """Link node_modules into a temporary directory without modifying the SDK checkout or extracted pin copy."""
    if os.name == "nt":
        if str(target).startswith("\\\\"):
            # Windows NTFS junctions cannot target UNC shares (e.g. \\wsl.localhost); skip Linux .bin symlinks.
            shutil.copytree(target, link_path, ignore=shutil.ignore_patterns(".bin"))
            return
        subprocess.run(["cmd", "/c", "mklink", "/J", str(link_path), str(target)], check=True, capture_output=True)
    else:
        os.symlink(target, link_path, target_is_directory=True)


def _unlink_dir(link_path):
    if not link_path.exists() and not link_path.is_symlink():
        return
    if os.name == "nt":
        try:
            os.rmdir(link_path)
        except OSError:
            shutil.rmtree(link_path)
    else:
        link_path.unlink()


def _check_a11y_deps(sdk_dir, node_modules):
    """Verify node_modules matches the exact versions declared in the pinned SDK's tools/site/a11y/package.json."""
    pkg_file = sdk_dir / "tools/site/a11y/package.json"
    if not pkg_file.is_file():
        return
    wanted = json.loads(pkg_file.read_text(encoding="utf-8")).get("dependencies") or {}
    install_hint = f"npm ci --prefix {node_modules.parent}"
    for name, expected in sorted(wanted.items()):
        installed_file = node_modules / name / "package.json"
        if not installed_file.is_file():
            raise SystemExit(f"readme_kit: {name} {expected} is missing in {node_modules}: run {install_hint}")
        got = json.loads(installed_file.read_text(encoding="utf-8")).get("version")
        if got != expected:
            raise SystemExit(f"readme_kit: {name} is {got}, pinned SDK requires {expected}: run {install_hint}")


def run_audit(sdk_dir, target, commit="", sdk=SDK):
    """Run audit.mjs from the pinned SDK copy using version-checked node_modules from sdk without touching either folder."""
    audit_src = sdk_dir / "tools/site/a11y/audit.mjs"
    if not audit_src.is_file():
        raise SystemExit(f"readme_kit: pinned SDK does not contain {audit_src}")
    node_modules = sdk / "tools/site/a11y/node_modules"
    if not node_modules.is_dir():
        raise SystemExit(f"readme_kit: {node_modules} is missing: run npm ci --prefix {node_modules.parent}")
    _check_a11y_deps(sdk_dir, node_modules)
    if commit:
        print(f"audit: sdk {commit}")
    with tempfile.TemporaryDirectory(prefix="minesweeper-audit-") as tmp:
        staged_script = Path(tmp, "audit.mjs")
        shutil.copy2(audit_src, staged_script)
        nm_link = Path(tmp, "node_modules")
        _link_dir(node_modules, nm_link)
        try:
            return subprocess.run(["node", str(staged_script), str(target), "program"]).returncode
        finally:
            _unlink_dir(nm_link)


def build_and_audit(root, sdk_dir, commit, out_dir, sdk=SDK, links=False, boundary=None):
    """Build with the pinned SDK into a sibling staging dir inside boundary (default: root), audit, and promote only on exit 0."""
    program_pages, program_site = _load_sdk_modules(sdk_dir)
    out_path = Path(out_dir)
    effective_boundary = root if boundary is None else boundary
    try:
        files = program_pages.site(root)
        state = {}
        staged = program_site.stage(files, out_path, boundary=effective_boundary, _state=state)
        try:
            code = run_audit(sdk_dir, staged, commit=commit, sdk=sdk)
            if code:
                shutil.rmtree(staged, ignore_errors=True)
                print(f"error: audit failed (exit {code}); previous site at {out_path} kept", file=sys.stderr)
                return code
            program_site.promote(staged, out_path, **state)
        except BaseException:
            if staged.exists():
                shutil.rmtree(staged, ignore_errors=True)
            raise
        if links:
            fact = program_pages.facts(root)
            gone, unknown = program_pages.outward(files, fact["address"], fact["repository"])
            for text in unknown:
                print(f"not known: {text}")
            if gone:
                for fault in gone:
                    print(f"error: {fault}", file=sys.stderr)
                return 1
            if unknown:
                return 1
    except (program_pages.PageError, program_site.SiteError) as error:
        for fault in error.faults:
            print(f"error: {fault}", file=sys.stderr)
        return 1
    except program_pages.NotLooked as error:
        print(f"not known: {error}", file=sys.stderr)
        return 1
    print(f"site: {sum(name.endswith('.html') for name in files)} pages in {out_path} (sdk {commit})")
    return 0


def check_guide(root=ROOT):
    """Run Guide(root).check() without writing bytecode."""
    sys.dont_write_bytecode = True
    tests_dir = str(root / "tests")
    inserted = False
    if tests_dir not in sys.path:
        sys.path.insert(0, tests_dir)
        inserted = True
    try:
        import test_guide
        return test_guide.Guide(root).check()
    finally:
        if inserted and tests_dir in sys.path:
            sys.path.remove(tests_dir)


def parse_args(argv):
    parser = argparse.ArgumentParser(add_help=False)
    parser.add_argument("command", choices=("screenshots", "readme", "guide", "site", "check", "audit", "live"))
    parser.add_argument("--out")
    parser.add_argument("--audit", action="store_true")
    parser.add_argument("--links", action="store_true")
    parser.add_argument("--base")
    parser.add_argument("--live", action="store_true")
    return parser.parse_known_args(argv)


def main(argv=None):
    argv = list(sys.argv[1:] if argv is None else argv)
    if not argv or argv[0] not in ("screenshots", "readme", "guide", "site", "check", "audit", "live"):
        raise SystemExit(__doc__.strip())
    args, rest = parse_args(argv)
    if args.command == "guide":
        if rest:
            raise SystemExit(f"error: guide does not accept extra arguments: {' '.join(rest)}")
        faults = check_guide(ROOT)
        if faults:
            for fault in faults:
                print(f"error: guide: {fault}", file=sys.stderr)
            raise SystemExit(1)
        print("guide: as it should be")
        raise SystemExit(0)
    if args.command == "check":
        forwarded = list(argv[1:])
        pages_code = subprocess.run([sys.executable, "-B", str(kit()), "check", str(ROOT), *forwarded]).returncode
        faults = check_guide(ROOT)
        for fault in faults:
            print(f"error: guide: {fault}", file=sys.stderr)
        raise SystemExit(1 if (pages_code or faults) else 0)
    if args.command == "audit":
        if len(rest) != 1:
            raise SystemExit("usage: python3 tools/readme_kit.py audit DIR")
        commit, sdk_dir = pinned_sdk()
        raise SystemExit(run_audit(sdk_dir, Path(rest[0]), commit=commit))
    if args.command == "live":
        commit, sdk_dir = pinned_sdk()
        live_script = sdk_dir / "tools/site/live.py"
        if not live_script.is_file():
            raise SystemExit(f"readme_kit: pinned SDK does not contain {live_script}")
        print(f"live: sdk {commit}")
        forwarded = [*rest, *(["--base", args.base] if args.base is not None else [])]
        raise SystemExit(subprocess.run([sys.executable, "-B", str(live_script), *forwarded]).returncode)
    if args.command == "site" and args.out:
        commit, sdk_dir = pinned_sdk()
        if args.audit:
            if rest:
                raise SystemExit(f"error: site --audit does not accept extra arguments: {' '.join(rest)}")
            raise SystemExit(build_and_audit(ROOT, sdk_dir, commit, args.out, links=args.links, boundary=ROOT))
        _, program_site = _load_sdk_modules(sdk_dir)
        try:
            program_site._check_out(Path(args.out), boundary=ROOT)
        except program_site.SiteError as error:
            raise SystemExit("\n".join(f"error: {fault}" for fault in error.faults))
        forwarded = list(argv[1:])
        raise SystemExit(subprocess.run([sys.executable, "-B", str(sdk_dir / "tools/program_pages.py"), "site", str(ROOT), *forwarded]).returncode)
    if args.command == "site" and args.audit:
        raise SystemExit("error: site --audit requires --out DIR")
    forwarded = list(argv[1:])
    raise SystemExit(subprocess.run([sys.executable, "-B", str(kit()), args.command, str(ROOT), *forwarded]).returncode)


if __name__ == "__main__":
    main()
