"""The pages of this program, made and checked by the SDK of the very commit in sdk.json.

    python3 tools/readme_kit.py screenshots      the pictures of docs/screenshots, from the capture build
    python3 tools/readme_kit.py readme           the parts of README.md that app.json says
    python3 tools/readme_kit.py check [--live]   everything, with --live what GitHub says too

The SDK beside this repository can be a newer one, whose pages look different. Every option of its tools/program_pages.py
works here as well.
"""
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SDK = ROOT.parent / "SDK"


def kit(root=ROOT, sdk=SDK):
    """tools/program_pages.py of the pinned commit, copied out of the history of the SDK as the build does it."""
    if not (sdk / "tools/app_build.py").is_file():
        raise SystemExit(f"readme_kit: Impossible SDK is not in {sdk}: docs/building.md says how to get it")
    if str(sdk / "tools") not in sys.path:
        sys.path.append(str(sdk / "tools"))
    import app_build
    return app_build.sdk_at(app_build.pinned(root), sdk) / "tools/program_pages.py"


def main():
    if len(sys.argv) < 2 or sys.argv[1] not in ("screenshots", "readme", "site", "check"):
        raise SystemExit(__doc__.strip())
    raise SystemExit(subprocess.run([sys.executable, "-B", str(kit()), sys.argv[1], str(ROOT), *sys.argv[2:]]).returncode)


if __name__ == "__main__":
    main()
