"""Run from WSL after app_build.py. Only the disposable SDK guest receives input."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
SDK = ROOT.parent / 'SDK'
sys.path.insert(0, str(SDK / 'tools/winvm'))
import live


def pack(work):
    job = work / 'in'
    script = job / 'repo/reference/live_job.py'
    script.parent.mkdir(parents=True)
    shutil.copyfile(ROOT / 'tests/caption_guest.py', script)
    exe = job / 'Minesweeper.exe'
    shutil.copyfile(ROOT / 'build/linux/Minesweeper.exe', exe)
    print('Minesweeper.exe SHA256', hashlib.sha256(exe.read_bytes()).hexdigest(), flush=True)
    pin = json.loads((ROOT / 'sdk.json').read_text())['commit']
    helper = subprocess.check_output(['git', '-C', SDK, 'show', pin + ':tests/caption_window.py'])
    (job / 'caption_window.py').write_bytes(helper)
    with zipfile.ZipFile(live.fetch(live.read(live.HERE / 'needs.json')['python'])) as archive:
        archive.extractall(job / 'python')
    return work


if __name__ == '__main__':
    with tempfile.TemporaryDirectory(dir=live.windows_temp(), prefix='mines-caption-') as temp:
        sys.exit(live.attempt(SDK, live.settings_of(SDK), packer=lambda _: pack(Path(temp))))
